#include "LabScene.h"
#include "ClonedResources.h"
#include "LabObject.h"

#include <blue_sky/DebugLog.h>
#include <blue_sky/GameMain.h>
#include <blue_sky/GameObjectRef.h>
#include <blue_sky/Input.h>
#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/lab/LabScript.h>
#include <blue_sky/dev/DevOptions.h>
#include <blue_sky/ecs/component/ObjectRenderComponent.h>
#include <blue_sky/ecs/component/VertexListComponent.h>
#include <blue_sky/ecs/system/ObjectAnimationSystem.h>
#include <blue_sky/ecs/system/ObjectRenderDataSystem.h>
#include <blue_sky/ecs/system/ParticleVertexSystem.h>
#include <blue_sky/ecs/system/VertexListRenderSystem.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/ecs/EntityManager.h>
#include <core/ecs/component/CameraComponent.h>
#include <core/ecs/component/ParticleSystemComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/ecs/system/ParticleSystem.h>
#include <core/graphics/EffectTechnique.h>
#include <core/graphics/LightDirection.h>
#include <core/graphics/Shader.h>
#include <core/graphics/TextStyle.h>

#include <common/math.h>

#include <game/MainLoop.h>

#include <win/Tablet.h>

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
constexpr const char_t* MODEL_DIRECTORY = "media/model";
constexpr float_t MOVE_SPEED = 6.f;				///< キーで見る位置を動かす速さ（m／秒）
constexpr float_t FAST_MOVE_SPEED = 18.f;
constexpr float_t DEFAULT_FOV = 30.f;			///< 正面から見た形がゆがまないように、狭くする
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

} // namespace

LabScene::LabScene( GameMain& game_main )
	: Scene( game_main )
	, directory_( std::filesystem::u8path( get_game_main()->get_dev_options().lab_directory ) )
	, background_( DEFAULT_BACKGROUND )
{
	get_graphics_manager()->load_paper_textures();		// 紙の模様を使う見た目のため

	get_entity_manager()->add_system< ecs::ObjectAnimationSystem >( 0 );
	get_entity_manager()->add_system< ecs::ObjectRenderDataSystem >( 0, get_graphics_manager() );
	get_entity_manager()->add_system< core::ecs::ParticleSystem >( 0 );
	get_entity_manager()->add_system< ecs::ParticleVertexSystem >( 1 );
	get_entity_manager()->add_system< ecs::VertexListRenderSystem >( core::ecs::RENDER_PRIORITY, get_graphics_manager() );

	auto* camera = get_entity_manager()->create_entity();
	camera_transform_ = camera->add_component< core::ecs::TransformComponent >();
	camera_transform_->transform.set_identity();

	camera_component_ = camera->add_component< core::ecs::CameraComponent >();
	camera_component_->fov = DEFAULT_FOV;
	get_graphics_manager()->set_main_camera_info( camera_transform_, camera_component_ );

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
	if ( get_graphics_manager()->is_sky_box_set() ) { get_graphics_manager()->unset_sky_box(); }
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
	text_.clear();
	if ( get_graphics_manager()->is_sky_box_set() ) { get_graphics_manager()->unset_sky_box(); }
	is_left_drag_used_ = false;
	* camera_component_ = { };
	camera_component_->fov = DEFAULT_FOV;
	get_graphics_manager()->set_light_direction( core::graphics::LightDirection::get_default() );

	if ( ! is_view_kept_ )
	{
		orbit_ = { };
	}

	script_ = std::make_unique< lab::LabScript >( read_file( directory_ / std::filesystem::u8path( folder ) / "main.lua" ), folder + "/main.lua", [this] ( sol::state& lua ) { bind( lua ); } );
	script_->inherit_values( old_parameters );
	script_->setup();

	if ( ! script_->get_error().empty() )
	{
		debug_log( "[Lab] " + script_->get_error() );
	}
}

/// main.lua から呼べる関数を登録する
void LabScene::bind( sol::state& lua )
{
	LabObject::bind( lua );

	lua.set_function( "add_model", [this] ( const string_t& model_name, sol::optional< float_t > x, sol::optional< float_t > y, sol::optional< float_t > z )
	{
		return make_object( add_model( model_name, Vector( x.value_or( 0.f ), y.value_or( 0.f ), z.value_or( 0.f ) ) ) );
	} );

	lua.set_function( "add_lines", [this] { return make_object( add_vertex_list( ecs::VertexListComponent::LINE ) ); } );
	lua.set_function( "add_points", [this] { return make_object( add_vertex_list( ecs::VertexListComponent::POINT ) ); } );
	lua.set_function( "add_particles", [this]
	{
		const auto id = add_vertex_list( ecs::VertexListComponent::PARTICLE );
		get_entity_manager()->find( id )->add_component< core::ecs::ParticleSystemComponent >();
		return make_object( id );
	} );

	lua.set_function( "model_names", [this] { return sol::as_table( find_model_names() ); } );
	lua.set_function( "shader_names", [this] { return sol::as_table( find_model_shader_names() ); } );

	lua.set_function( "camera", [this] ( float_t distance, sol::optional< float_t > yaw, sol::optional< float_t > pitch )
	{
		if ( ! is_view_kept_ ) { orbit_ = { Vector( 0.f, 0.f, 0.f ), distance, yaw.value_or( 0.f ), pitch.value_or( 0.f ) }; }
	} );

	lua.set_function( "camera_lens", [this] ( float_t fov, sol::optional< float_t > near_clip, sol::optional< float_t > far_clip )
	{
		const core::ecs::CameraComponent initial;
		const float_t n = near_clip.value_or( initial.near_clip ), f = far_clip.value_or( initial.far_clip );

		if ( fov <= 0.f || fov >= 180.f || n <= 0.f || f <= n ) { throw std::runtime_error( "視野の角度は 0 より大きく 180 より小さく、映る距離は 0 < 近い方 < 遠い方 にしてください" ); }

		camera_component_->fov = fov;
		camera_component_->near_clip = n;
		camera_component_->far_clip = f;
	} );

	lua.set_function( "use_left_drag", [this] ( bool is_used ) { is_left_drag_used_ = is_used; } );
	lua.set_function( "pen", [this] ( sol::optional< float_t > depth )
	{
		const auto pen = get_pen( depth.value_or( 0.f ) );
		return std::make_tuple( pen.position.x(), pen.position.y(), pen.position.z(), pen.pressure, pen.is_eraser, pen.azimuth, pen.altitude );
	} );

	lua.set_function( "place_on_pen_plane", [this] ( LabObject& plane, float_t depth )
	{
		plane.set_transform( get_pen_plane_center( depth ), make_rotation( -90.f, 0.f, 0.f ) * camera_transform_->transform.get_rotation() );
	} );

	lua.set_function( "show_text", [this] ( const string_t& text ) { text_ = text; } );
	lua.set_function( "sky", [this] ( const string_t& name ) { get_graphics_manager()->set_sky_box( name.c_str() ); } );

	lua.set_function( "background", [this] ( float_t r, float_t g, float_t b ) { background_ = Color( r, g, b, 1.f ); } );
	lua.set_function( "light", [this] ( float_t x, float_t y, float_t z )
	{
		if ( ! get_graphics_manager()->set_light_direction( Vector( x, y, z, 0.f ) ) ) { throw std::runtime_error( "光の向きが 0 です" ); }
	} );
}

LabObject LabScene::make_object( core::ecs::EntityId id )
{
	return LabObject( get_graphics_manager(), get_entity_manager(), resources_.get(), id, [this] ( core::ecs::EntityId entity_id, const string_t& text )
	{
		std::erase_if( labels_, [entity_id] ( const Label& l ) { return l.entity_id == entity_id; } );
		labels_.push_back( { entity_id, text } );
	} );
}

/// add_model で置けるモデルの名前
std::vector< string_t > LabScene::find_model_names() const
{
	constexpr std::string_view EXTENSION = ".bin.fbx";
	std::vector< string_t > names;
	std::error_code error;

	for ( const auto& file : std::filesystem::directory_iterator( MODEL_DIRECTORY, error ) )
	{
		if ( auto name = to_utf8( file.path().filename() ); name.ends_with( EXTENSION ) )
		{
			names.push_back( name.substr( 0, name.size() - EXTENSION.size() ) );
		}
	}

	std::ranges::sort( names );
	return names;
}

/// モデルの見た目に使えるシェーダーの名前（骨の版は、骨のあるモデルに自動で選ばれるので出さない）
std::vector< string_t > LabScene::find_model_shader_names() const
{
	const auto* graphics_manager = get_graphics_manager();
	std::vector< string_t > names;

	for ( const auto& name : graphics_manager->get_effect_technique_names() )
	{
		const auto* technique = graphics_manager->get_effect_technique( name.c_str() );
		const auto* layout = graphics_manager->find_input_layout( technique );
		const bool is_model_vertex = layout && ( layout == graphics_manager->get_input_layout( "main" ) || layout == graphics_manager->get_input_layout( "2d" ) );
		const auto& buffers = technique->get_interface().constant_buffers;
		const bool uses_object = std::ranges::find( buffers, int( ObjectConstantBuffer::SLOT ), & core::graphics::ShaderConstantBuffer::slot ) != buffers.end();

		if ( is_model_vertex && uses_object && ! name.ends_with( "_instanced" ) )
		{
			names.push_back( name );
		}
	}

	std::ranges::sort( names );
	return names;
}

/// 頂点を直接渡して描く物（線・点・粒）を置く
core::ecs::EntityId LabScene::add_vertex_list( const ecs::VertexListComponent::Layout& layout )
{
	auto* entity = get_entity_manager()->create_entity();
	entity->add_component< core::ecs::TransformComponent >()->transform.set_identity();
	entity->add_component< ecs::VertexListComponent >()->layout = layout;

	objects_.push_back( entity->get_id() );

	return entity->get_id();
}

/// ペンで描く面（見ている向きに垂直）の中心。depth は、見る中心から奥へ動かす距離
Vector LabScene::get_pen_plane_center( float_t depth ) const
{
	return camera_transform_->transform.get_position() + camera_transform_->transform.forward() * ( orbit_.distance + depth );
}

/**
 * ペン（ペンタブレットかマウス）の今の状態
 *
 * @param depth 描く面の奥行き（get_pen_plane_center）
 */
LabScene::Pen LabScene::get_pen( float_t depth ) const
{
	const auto& io = ImGui::GetIO();
	const auto& transform = camera_transform_->transform;

	// マウスの指す向きと、描く面との交点
	const float_t distance = orbit_.distance + depth;
	const float_t half_height = std::tan( math::degree_to_radian( camera_component_->fov ) * 0.5f ) * distance;
	const float_t half_width = half_height * get_width() / get_height();
	const float_t x = io.MousePos.x / get_width() * 2.f - 1.f, y = 1.f - io.MousePos.y / get_height() * 2.f;

	Pen pen;
	pen.position = get_pen_plane_center( depth ) + transform.right() * ( x * half_width ) + transform.up() * ( y * half_height );

	// ペンの番号は、1 が描く側、2 が消す側。ペンを使っていなければ 0 で、マウスは筆圧の代わりに半分の強さにする
	const auto* tablet = get_game_main()->get_app()->get_tablet();
	const int cursor = tablet ? tablet->get_cursor_index() : 0;

	if ( tablet )
	{
		pen.azimuth = tablet->get_azimuth();
		pen.altitude = tablet->get_altitude();
	}

	if ( ! io.WantCaptureMouse && ImGui::IsMouseDown( ImGuiMouseButton_Left ) )
	{
		pen.pressure = cursor == 0 ? 0.5f : tablet->get_pressure();
		pen.is_eraser = cursor == 2;
	}

	return pen;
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

/// 見る位置を動かす（ドラッグで回る・ホイールで近づく・移動のキーで中心ごと動く）
void LabScene::update_camera()
{
	const auto& io = ImGui::GetIO();

	if ( ! io.WantCaptureMouse )
	{
		if ( ( ! is_left_drag_used_ && ImGui::IsMouseDown( ImGuiMouseButton_Left ) ) || ImGui::IsMouseDown( ImGuiMouseButton_Right ) )
		{
			orbit_.yaw += io.MouseDelta.x * 0.3f;
			orbit_.pitch = std::clamp( orbit_.pitch + io.MouseDelta.y * 0.3f, -89.f, 89.f );
		}

		orbit_.distance = std::clamp( orbit_.distance * std::pow( 0.9f, io.MouseWheel ), 0.2f, 500.f );
	}

	auto& transform = camera_transform_->transform;
	transform.set_rotation( make_rotation( orbit_.pitch, orbit_.yaw, 0.f ) );

	const auto* input = get_input();
	const float_t step = ( input->press( Input::Button::R2 ) ? FAST_MOVE_SPEED : MOVE_SPEED ) * get_elapsed_time();
	const auto axis = [&] ( Input::Button plus, Input::Button minus ) { return ( float_t( input->press( plus ) ) - float_t( input->press( minus ) ) ) * step; };

	orbit_.center += transform.right() * axis( Input::Button::RIGHT, Input::Button::LEFT );
	orbit_.center += transform.up() * axis( Input::Button::L, Input::Button::L2 );
	orbit_.center += transform.forward() * axis( Input::Button::UP, Input::Button::DOWN );

	transform.set_position( orbit_.center - transform.forward() * orbit_.distance );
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
	graphics_manager->render_background();		// sky で空を決めたとき
	get_entity_manager()->render();				// 線・点・粒。半透明のモデル（案内の板など）を重ねられるように、先に描く
	graphics_manager->render_object_meshes();

	render_labels();

	if ( ! text_.empty() )
	{
		graphics_manager->draw_text( 14.f, get_height() * 0.6f, static_cast< float_t >( get_width() ), static_cast< float_t >( get_height() ), text_.c_str(), Color::White );
	}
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
		const auto* render = entity ? entity->get_component< ecs::ObjectRenderComponent >() : nullptr;
		const auto* list = entity ? entity->get_component< ecs::VertexListComponent >() : nullptr;

		if ( ! ( render && render->is_visible ) && ! ( list && list->is_visible ) )
		{
			continue;	// 片付けた物・隠した物
		}

		// 物を囲む球の、下の端（線・点・粒は、置いた場所）
		const auto* model = render ? get_graphics_manager()->resolve_model( render->model ) : nullptr;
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
	ImGui::SetNextWindowSize( ImVec2( window_width, 0.f ) );		// 高さは中身に合わせる（入りきらなければ、窓の中で送る）
	ImGui::SetNextWindowSizeConstraints( ImVec2( 0.f, 0.f ), ImVec2( width, height * 0.9f ) );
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

	ImGui::Separator();
	const auto& eye = camera_transform_->transform.get_position();
	ImGui::Text( "%lu fps ・ 描く命令 %u 回 ・ パス %u", get_main_loop()->get_last_fps(), get_graphics_manager()->get_draw_count(), get_graphics_manager()->get_pass_count() );
	ImGui::Text( "%.1f 秒 ・ 目の位置 %.1f, %.1f, %.1f", get_total_elapsed_time(), eye.x(), eye.y(), eye.z() );
	ImGui::End();

	if ( script_ && ! script_->get_parameters().empty() )
	{
		ImGui::SetNextWindowPos( ImVec2( width - 10.f, 10.f ), ImGuiCond_FirstUseEver, ImVec2( 1.f, 0.f ) );
		ImGui::SetNextWindowSize( ImVec2( window_width * 1.3f, 0.f ) );
		ImGui::SetNextWindowSizeConstraints( ImVec2( 0.f, 0.f ), ImVec2( width, height * 0.9f ) );
		ImGui::Begin( "調整" );
		ImGui::PushItemWidth( ImGui::GetWindowWidth() * 0.45f );

		using Kind = lab::LabScript::Parameter::Kind;

		for ( auto& p : script_->get_parameters() )
		{
			const string_t label = p.label + "##" + p.name;

			switch ( p.kind )
			{
				case Kind::NUMBER:
					ImGui::SliderFloat( label.c_str(), & p.value, p.min, p.max, "%.2f" );
					break;

				case Kind::FLAG:
					if ( bool value = p.value != 0.f; ImGui::Checkbox( label.c_str(), & value ) ) { p.value = value ? 1.f : 0.f; }
					break;

				case Kind::CHOICE:
					if ( ImGui::BeginCombo( label.c_str(), p.choices[ static_cast< size_t >( p.value ) ].c_str(), ImGuiComboFlags_HeightLarge ) )
					{
						for ( size_t n = 0; n < p.choices.size(); n++ )
						{
							if ( ImGui::Selectable( p.choices[ n ].c_str(), n == static_cast< size_t >( p.value ) ) ) { p.value = static_cast< float_t >( n ); }
						}

						ImGui::EndCombo();
					}
					break;

				case Kind::BUTTON:
					if ( ImGui::Button( label.c_str() ) ) { p.value = 1.f; }
					break;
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
