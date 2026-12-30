#include "LabScene.h"
#include "ClonedResources.h"

#include <blue_sky/DebugLog.h>
#include <blue_sky/GameMain.h>
#include <blue_sky/GameObjectRef.h>
#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/lab/LabScript.h>
#include <blue_sky/dev/DevOptions.h>
#include <blue_sky/ecs/component/AnimationComponent.h>
#include <blue_sky/ecs/component/ObjectRenderComponent.h>
#include <blue_sky/ecs/system/ObjectAnimationSystem.h>
#include <blue_sky/ecs/system/ObjectRenderDataSystem.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/ecs/EntityManager.h>
#include <core/ecs/component/CameraComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/graphics/LightDirection.h>
#include <core/graphics/Shader.h>
#include <core/graphics/TextStyle.h>

#include <common/math.h>

#include <boost/algorithm/string/join.hpp>
#include <boost/algorithm/string/replace.hpp>
#include <imgui.h>

#include <algorithm>
#include <fstream>
#include <sstream>

namespace blue_sky
{

namespace
{

constexpr float_t WATCH_INTERVAL = 0.5f;		///< ファイルが変わったかを調べる間隔（秒）
constexpr const char_t* SHADER_LIBRARY = "media/shader";
const Color DEFAULT_BACKGROUND( 0.62f, 0.78f, 0.90f, 1.f );

string_t read_file( const std::filesystem::path& path )
{
	std::ifstream in( path, std::ios::binary );
	std::stringstream ss;
	ss << in.rdbuf();
	string_t s = ss.str();

	return s.starts_with( "\xEF\xBB\xBF" ) ? s.substr( 3 ) : s;	// Lua は BOM を読めない
}

string_t to_utf8( const std::filesystem::path& path )
{
	const auto s = path.u8string();
	return string_t( s.begin(), s.end() );
}

Quaternion make_rotation( float_t x, float_t y, float_t z )
{
	return Quaternion::from_yaw_pitch_roll( math::degree_to_radian( y ), math::degree_to_radian( x ), math::degree_to_radian( z ) );
}

/**
 * main.lua に渡す、物 1 つ
 *
 * 物は番号（EntityId）で指すので、片付けた後に触っても壊れず、理由の付いた誤りになる
 */
class LabObject
{
private:
	graphics::GraphicsManager* graphics_manager_;
	core::ecs::EntityManager* entity_manager_;
	ClonedResources* resources_;
	core::ecs::EntityId id_;
	std::function< void( core::ecs::EntityId, const string_t& ) > set_label_;

	template< typename Component >
	Component& get() const
	{
		auto* entity = entity_manager_->find( id_ );
		if ( ! entity ) { throw std::runtime_error( "もう片付けた物です" ); }
		return * entity->get_component< Component >();
	}

	Transform& transform() const { return get< core::ecs::TransformComponent >().transform; }
	graphics::Model& model() const { return * graphics_manager_->resolve_model( get< ecs::ObjectRenderComponent >().model ); }

	/// 面のまとまりごとの見た目のうち、name の値を持つものへ、apply を行う
	template< typename Function >
	void apply_parameter( const string_t& name, const Function& apply ) const
	{
		bool is_found = false;
		string_t names;

		for ( size_t n = 0; n < model().get_shader_count(); n++ )
		{
			auto* shader = model().get_shader_at( n );

			for ( const auto& p : shader->get_parameter_list() )
			{
				names += ( names.empty() ? "" : "・" ) + p.name;

				if ( p.name == name )
				{
					apply( shader, p );
					is_found = true;
				}
			}
		}

		if ( ! is_found )
		{
			throw std::runtime_error( "シェーダーに " + name + " という値はありません（使える値 : " + ( names.empty() ? "なし" : names ) + "）" );
		}
	}

public:
	LabObject( graphics::GraphicsManager* g, core::ecs::EntityManager* e, ClonedResources* r, core::ecs::EntityId id, std::function< void( core::ecs::EntityId, const string_t& ) > set_label )
		: graphics_manager_( g ), entity_manager_( e ), resources_( r ), id_( id ), set_label_( std::move( set_label ) )
	{
	}

	void set_position( float_t x, float_t y, float_t z ) { transform().set_position( Vector( x, y, z ) ); }
	void move( float_t x, float_t y, float_t z ) { transform().set_position( transform().get_position() + Vector( x, y, z, 0.f ) ); }
	void set_rotation( float_t x, float_t y, float_t z ) { transform().set_rotation( make_rotation( x, y, z ) ); }
	void rotate( float_t x, float_t y, float_t z ) { transform().set_rotation( transform().get_rotation() * make_rotation( x, y, z ) ); }
	void set_visible( bool v ) { get< ecs::ObjectRenderComponent >().is_visible = get< ecs::ObjectRenderComponent >().is_mesh_visible = v; }
	void set_label( const string_t& text ) { set_label_( id_, text ); }

	/// 見た目を替える。物の色の画像は引き継ぐ。骨のあるモデルなら、骨で動く版を選ぶ
	void set_shader( const string_t& look )
	{
		const string_t name = model().get_shader_name( look );
		const auto* original = graphics_manager_->find_shader( name.c_str() );

		if ( ! original )
		{
			throw std::runtime_error( "シェーダー " + name + " がありません（.fx の TECHNIQUE に書いた名前を渡してください）" );
		}

		for ( size_t n = 0; n < model().get_shader_count(); n++ )
		{
			auto* shader = graphics_manager_->clone_shader( original );
			resources_->add( shader );

			if ( ! shader->get_texture_at( 0 ) )
			{
				shader->set_texture_at( 0, model().get_shader_at( n )->get_texture_at( 0 ) );
			}

			model().set_shader_at( n, shader );
		}
	}

	/// 骨のあるモデルの動きを、繰り返し再生する
	void play_animation( const string_t& name, sol::optional< float_t > speed )
	{
		const auto* entity = entity_manager_->find( id_ );
		const auto* animation = entity ? entity->get_component< ecs::AnimationComponent >() : nullptr;

		if ( ! animation )
		{
			throw std::runtime_error( "このモデルには動きがありません" );
		}

		const auto* set = animation->player->get_skinning_animation_set();

		if ( ! set->get_skinning_animation( name.c_str() ) )
		{
			throw std::runtime_error( "動き " + name + " がありません（使える名前 : " + boost::algorithm::join( set->get_skinning_animation_names(), "・" ) + "）" );
		}

		animation->player->play( name.c_str(), false, true );
		animation->player->set_speed( speed.value_or( 1.f ) );
	}

	/// シェーダーの cbuffer Material の値を変える
	void set( const string_t& name, float_t x, sol::optional< float_t > y, sol::optional< float_t > z, sol::optional< float_t > w )
	{
		apply_parameter( name, [&] ( core::graphics::Shader* shader, const core::graphics::ShaderParameter& p )
		{
			if ( p.is_int ) { shader->set_int( name.c_str(), static_cast< int_t >( x ) ); }
			else if ( p.component_count == 1 ) { shader->set_float( name.c_str(), x ); }
			else { shader->set_vector( name.c_str(), Vector( x, y.value_or( 0.f ), z.value_or( 0.f ), w.value_or( 1.f ) ) ); }
		} );
	}

	/// シェーダーの画像を替える。name はシェーダーの Texture2D の名前
	void set_texture( const string_t& name, const string_t& path )
	{
		auto* texture = graphics_manager_->load_texture( path.c_str() );

		if ( ! texture )
		{
			throw std::runtime_error( "画像 " + path + " を読めません" );
		}

		for ( size_t n = 0; n < model().get_shader_count(); n++ )
		{
			model().get_shader_at( n )->set_texture( name.c_str(), texture );
		}
	}
};

} // namespace

LabScene::LabScene( GameMain& game_main )
	: Scene( game_main )
	, directory_( std::filesystem::u8path( get_game_main()->get_dev_options().lab_directory ) )
	, background_( DEFAULT_BACKGROUND )
{
	get_entity_manager()->add_system< ecs::ObjectAnimationSystem >( 0 );
	get_entity_manager()->add_system< ecs::ObjectRenderDataSystem >( 0, get_graphics_manager() );

	auto* camera = get_entity_manager()->create_entity();
	camera_transform_ = camera->add_component< core::ecs::TransformComponent >();
	camera_transform_->transform.set_identity();

	auto* camera_component = camera->add_component< core::ecs::CameraComponent >();
	camera_component->fov = 30.f;	// 正面から見た形がゆがまないように、狭くする
	get_graphics_manager()->set_main_camera_info( camera_transform_, camera_component );

	find_entries();
	load_shaders();
	file_stamp_ = make_file_stamp();

	const auto i = std::ranges::find( entries_, get_stage_name(), & Entry::folder );

	if ( ! entries_.empty() )
	{
		open( i != entries_.end() ? i->folder : entries_.front().folder );
	}
}

LabScene::~LabScene()
{
	script_.reset();
	get_graphics_manager()->set_light_direction( core::graphics::LightDirection::get_default() );
}

/// 見張るファイル（表現のフォルダーと、共通のシェーダー）の名前・時刻・大きさをつなぐ
string_t LabScene::make_file_stamp() const
{
	std::stringstream ss;
	std::error_code error;

	for ( const auto& directory : { directory_, std::filesystem::path( SHADER_LIBRARY ) } )
	{
		for ( const auto& file : std::filesystem::recursive_directory_iterator( directory, error ) )
		{
			if ( file.is_regular_file( error ) )
			{
				ss << to_utf8( file.path() ) << '|' << file.last_write_time( error ).time_since_epoch().count() << '|' << file.file_size( error ) << '\n';
			}
		}
	}

	return ss.str();
}

/// フォルダーを調べて、一覧を作る
void LabScene::find_entries()
{
	entries_.clear();
	std::error_code error;

	for ( const auto& folder : std::filesystem::directory_iterator( directory_, error ) )
	{
		if ( const auto path = folder.path() / "main.lua"; std::filesystem::exists( path, error ) )
		{
			const string_t folder_name = to_utf8( folder.path().filename() );
			const string_t title = lab::LabScript::find_title( read_file( path ) );
			entries_.push_back( { folder_name, title.empty() ? folder_name : title } );
		}
	}

	std::ranges::sort( entries_, { }, & Entry::folder );
}

/// 誤りの文から、表現のフォルダーより上の長い場所を省く（コンパイラは \ を 2 つ重ねて書く）
string_t LabScene::shorten_path( string_t text ) const
{
	auto directory = directory_;
	const string_t windows_path = directory.make_preferred().string() + "\\";

	for ( const auto& path : { directory_.string() + "/", directory_.generic_string() + "/", windows_path, boost::replace_all_copy( windows_path, "\\", "\\\\" ) } )
	{
		boost::replace_all( text, path, "" );
	}

	return text;
}

void LabScene::load_shaders()
{
	shader_error_.clear();

	for ( const auto& error : get_graphics_manager()->load_shaders( { SHADER_LIBRARY, directory_.string() } ) )
	{
		shader_error_ += shorten_path( error ) + "\n";
	}

	if ( ! shader_error_.empty() )
	{
		debug_log( "[Lab] " + shader_error_ );
	}
}

void LabScene::clear_objects()
{
	for ( const auto id : objects_ )
	{
		get_entity_manager()->destroy_entity( id );
	}

	objects_.clear();
	labels_.clear();
	resources_ = std::make_unique< ClonedResources >( get_graphics_manager() );
}

/**
 * 表現を開く。今と同じ表現なら、スライダーの値と見る位置をそのままにして読み直す
 */
void LabScene::open( const string_t& folder )
{
	is_view_kept_ = script_ && current_ == folder;

	const auto old_parameters = is_view_kept_ ? script_->get_parameters() : std::vector< lab::LabScript::Parameter >();

	script_.reset();
	clear_objects();

	current_ = folder;
	background_ = DEFAULT_BACKGROUND;
	get_graphics_manager()->set_light_direction( core::graphics::LightDirection::get_default() );

	if ( ! is_view_kept_ )
	{
		orbit_ = { };
	}

	const auto bind = [this] ( sol::state& lua )
	{
		lua.new_usertype< LabObject >( "Object", sol::no_constructor,
			"set_position", & LabObject::set_position,
			"move", & LabObject::move,
			"set_rotation", & LabObject::set_rotation,
			"rotate", & LabObject::rotate,
			"set_visible", & LabObject::set_visible,
			"set_label", & LabObject::set_label,
			"play_animation", & LabObject::play_animation,
			"set_shader", & LabObject::set_shader,
			"set", & LabObject::set,
			"set_texture", & LabObject::set_texture
		);

		lua.set_function( "add_model", [this] ( const string_t& model_name, sol::optional< float_t > x, sol::optional< float_t > y, sol::optional< float_t > z )
		{
			const auto id = add_model( model_name, Vector( x.value_or( 0.f ), y.value_or( 0.f ), z.value_or( 0.f ) ) );

			return LabObject( get_graphics_manager(), get_entity_manager(), resources_.get(), id, [this] ( core::ecs::EntityId entity_id, const string_t& text )
			{
				std::erase_if( labels_, [entity_id] ( const Label& l ) { return l.entity_id == entity_id; } );
				labels_.push_back( { entity_id, text } );
			} );
		} );

		lua.set_function( "camera", [this] ( float_t distance, sol::optional< float_t > yaw, sol::optional< float_t > pitch )
		{
			if ( ! is_view_kept_ ) { orbit_ = { distance, yaw.value_or( 0.f ), pitch.value_or( 0.f ) }; }
		} );

		lua.set_function( "background", [this] ( float_t r, float_t g, float_t b ) { background_ = Color( r, g, b, 1.f ); } );
		lua.set_function( "light", [this] ( float_t x, float_t y, float_t z )
		{
			if ( ! get_graphics_manager()->set_light_direction( Vector( x, y, z, 0.f ) ) ) { throw std::runtime_error( "光の向きが 0 です" ); }
		} );
	};

	script_ = std::make_unique< lab::LabScript >( read_file( directory_ / std::filesystem::u8path( folder ) / "main.lua" ), folder + "/main.lua", bind );
	script_->inherit_values( old_parameters );
	script_->setup();

	if ( ! script_->get_error().empty() )
	{
		debug_log( "[Lab] " + script_->get_error() );
	}
}

core::ecs::EntityId LabScene::add_model( const string_t& model_name, const Vector& position )
{
	auto* graphics_manager = get_graphics_manager();
	const auto* original = graphics_manager->load_model( model_name.c_str() );

	if ( ! original )
	{
		throw std::runtime_error( "モデル " + model_name + " を読めません（media/model にある名前を、拡張子なしで渡してください）" );
	}

	// 値を変えても、同じモデルを使うほかの物に影響しないように、見た目ごと複製する
	auto* model = graphics_manager->clone_model_with_shaders( original );

	for ( size_t n = 0; n < model->get_shader_count(); n++ )
	{
		resources_->add( model->get_shader_at( n ) );
	}

	auto* entity = get_entity_manager()->create_entity();

	auto* transform = entity->add_component< core::ecs::TransformComponent >();
	transform->transform.set_identity();
	transform->transform.set_position( position );

	auto* render = entity->add_component< ecs::ObjectRenderComponent >();
	render->object_constant_buffer = graphics_manager->create_constant_buffer( sizeof( ObjectConstantBufferData ), ObjectConstantBuffer::SLOT, core::graphics::ConstantBufferUsage::DYNAMIC );

	resources_->add( model );
	GameObjectRef( get_entity_manager(), graphics_manager, entity->get_id() ).set_model( model );	// 骨のあるモデルなら、動きの再生も付く

	objects_.push_back( entity->get_id() );

	return entity->get_id();
}

/// 保存されたファイルがあれば読み直す
void LabScene::watch_files()
{
	watch_wait_ -= get_elapsed_time();

	if ( watch_wait_ > 0.f )
	{
		return;
	}

	watch_wait_ = WATCH_INTERVAL;

	if ( auto stamp = make_file_stamp(); stamp != file_stamp_ )
	{
		file_stamp_ = std::move( stamp );

		find_entries();
		load_shaders();

		if ( ! entries_.empty() )
		{
			const bool is_left = std::ranges::find( entries_, current_, & Entry::folder ) != entries_.end();
			open( is_left ? current_ : entries_.front().folder );
		}
	}
}

/// マウスで見る位置を動かす（ドラッグで回る・ホイールで近づく）
void LabScene::update_camera()
{
	const auto& io = ImGui::GetIO();

	if ( ! io.WantCaptureMouse )
	{
		if ( ImGui::IsMouseDown( ImGuiMouseButton_Left ) || ImGui::IsMouseDown( ImGuiMouseButton_Right ) )
		{
			orbit_.yaw += io.MouseDelta.x * 0.3f;
			orbit_.pitch = std::clamp( orbit_.pitch + io.MouseDelta.y * 0.3f, -89.f, 89.f );
		}

		orbit_.distance = std::clamp( orbit_.distance * std::pow( 0.9f, io.MouseWheel ), 0.2f, 500.f );
	}

	auto& transform = camera_transform_->transform;
	transform.set_rotation( make_rotation( orbit_.pitch, orbit_.yaw, 0.f ) );
	transform.set_position( transform.forward() * -orbit_.distance );
}

string_t LabScene::get_error() const
{
	return shader_error_ + ( script_ ? script_->get_error() : string_t() );
}

void LabScene::update()
{
	Scene::update();

	watch_files();

	if ( script_ && script_->get_error().empty() )
	{
		script_->update( get_elapsed_time() );

		if ( ! script_->get_error().empty() )
		{
			debug_log( "[Lab] " + script_->get_error() );
		}
	}

	get_entity_manager()->update();

	update_camera();
	render_window();
}

void LabScene::render()
{
	auto* graphics_manager = get_graphics_manager();

	graphics_manager->setup_rendering();
	graphics_manager->clear_default_view( background_ );
	graphics_manager->render_object_meshes();

	render_labels();
}

/// 物の下に名前を書く
void LabScene::render_labels()
{
	const auto& frame = get_graphics_manager()->get_frame_render_data()->data();
	const auto view_projection = Matrix( frame.view ) * frame.projection;

	core::graphics::TextStyle style;
	style.font_size = get_height() * 0.026f;
	style.text_color = Color( 0.1f, 0.1f, 0.2f, 1.f );
	style.outline_color = Color::White;
	style.outline_width = 2.f;
	style.h_align = core::graphics::HAlign::CENTER;

	for ( const auto& label : labels_ )
	{
		const auto* entity = get_entity_manager()->find( label.entity_id );

		if ( ! entity )
		{
			continue;
		}

		// 物を囲む球の、下の端
		const auto* model = get_graphics_manager()->resolve_model( entity->get_component< ecs::ObjectRenderComponent >()->model );
		const float_t radius = model && model->get_mesh() ? model->get_mesh()->get_bounds().radius() : 0.f;

		Vector p = entity->get_component< core::ecs::TransformComponent >()->transform.get_position() - camera_transform_->transform.up() * radius;
		p.set_w( 1.f );
		p = p * view_projection;

		if ( p.w() <= 0.f )
		{
			continue;	// 目の後ろ
		}

		const float_t x = ( p.x() / p.w() * 0.5f + 0.5f ) * get_width();
		const float_t y = ( 0.5f - p.y() / p.w() * 0.5f ) * get_height();

		get_graphics_manager()->draw_text( x - 400.f, y, x + 400.f, y + style.font_size * 2.f, label.text.c_str(), style );
	}
}

void LabScene::render_window()
{
	const float_t width = static_cast< float_t >( get_width() ), height = static_cast< float_t >( get_height() );
	const float_t window_width = std::max( width * 0.24f, 360.f );

	// 誤りは、窓を隠していても出す
	if ( const auto error = get_error(); ! error.empty() )
	{
		ImGui::SetNextWindowPos( ImVec2( 10.f, height - 10.f ), ImGuiCond_Always, ImVec2( 0.f, 1.f ) );
		ImGui::SetNextWindowSize( ImVec2( width - 20.f, 0.f ) );
		ImGui::PushStyleColor( ImGuiCol_WindowBg, ImVec4( 0.45f, 0.05f, 0.08f, 0.95f ) );
		ImGui::Begin( "直すところ", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoFocusOnAppearing );
		ImGui::TextWrapped( "直すところがあります（直して保存すると、続きから動きます）" );
		ImGui::PushTextWrapPos( 0.f );
		ImGui::TextUnformatted( error.c_str() );
		ImGui::PopTextWrapPos();
		ImGui::End();
		ImGui::PopStyleColor();
	}

	if ( ! is_window_visible_ )
	{
		return;
	}

	string_t next;

	ImGui::SetNextWindowPos( ImVec2( 10.f, 10.f ), ImGuiCond_FirstUseEver );
	ImGui::SetNextWindowSize( ImVec2( window_width, 0.f ), ImGuiCond_FirstUseEver );
	ImGui::Begin( "表現の一覧（F7 : 窓を隠す）", & is_window_visible_ );

	for ( const auto& entry : entries_ )
	{
		if ( ImGui::Selectable( ( entry.title + "##" + entry.folder ).c_str(), entry.folder == current_ ) && entry.folder != current_ )
		{
			next = entry.folder;
		}
	}

	if ( entries_.empty() )
	{
		ImGui::TextWrapped( "%s に、main.lua を入れたフォルダーを作ってください", to_utf8( directory_ ).c_str() );
	}

	ImGui::End();

	if ( script_ && ! script_->get_parameters().empty() )
	{
		ImGui::SetNextWindowPos( ImVec2( width - 10.f, 10.f ), ImGuiCond_FirstUseEver, ImVec2( 1.f, 0.f ) );
		ImGui::SetNextWindowSize( ImVec2( window_width * 1.3f, 0.f ), ImGuiCond_FirstUseEver );
		ImGui::Begin( "調整" );
		ImGui::PushItemWidth( ImGui::GetWindowWidth() * 0.45f );

		for ( auto& p : script_->get_parameters() )
		{
			const string_t label = p.label + "##" + p.name;

			if ( p.is_flag )
			{
				bool value = p.value != 0.f;
				if ( ImGui::Checkbox( label.c_str(), & value ) ) { p.value = value ? 1.f : 0.f; }
			}
			else
			{
				ImGui::SliderFloat( label.c_str(), & p.value, p.min, p.max, "%.2f" );
			}
		}

		if ( ImGui::Button( "初めの値に戻す" ) )
		{
			for ( auto& p : script_->get_parameters() ) { p.value = p.default_value; }
		}

		ImGui::PopItemWidth();
		ImGui::End();
	}

	if ( ! next.empty() )
	{
		open( next );
	}
}

void LabScene::on_function_key_down( int key )
{
	if ( key == 7 )
	{
		is_window_visible_ = ! is_window_visible_;
	}
}

} // namespace blue_sky
