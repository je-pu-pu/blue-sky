#include "GraphicsManager.h"

#include <blue_sky/GameMain.h>
#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/graphics/SkyBox.h>
#include <blue_sky/graphics/Ground.h>
#include <blue_sky/graphics/ObjFileLoader.h>
#include <blue_sky/graphics/FbxFileLoader.h>
#include <blue_sky/graphics/shader/BypassShader.h>
#include <blue_sky/graphics/Direct3D11/Line.h>

#include <core/graphics/Direct3D11/PixelFormat.h>
#include <core/graphics/Direct3D11/PrimitiveTopology.h>
#include <core/graphics/Direct3D11/TextureReadback.h>
#include <core/graphics/Sprite.h>
#include <core/AsyncLoader.h>
#include <blue_sky/DebugLog.h>
#include <core/graphics/Direct3D11/GlyphAtlas.h>
#include <core/graphics/Direct3D11/Texture.h>
#include <core/graphics/Direct3D11/RenderTargetTexture.h>
#include <core/graphics/Direct3D11/BackBufferTexture.h>
#include <core/graphics/Direct3D11/Axis.h>
#include <core/graphics/Direct3D11/BulletDebugDraw.h>
#include <core/graphics/Direct3D11/Direct3D11.h>

#include <core/graphics/Direct3D11/InputLayout.h>
#include <core/graphics/Direct3D11/Effect.h>
#include <core/graphics/Direct3D11/EffectTechnique.h>
#include <core/graphics/Direct3D11/EffectPass.h>
#include <core/graphics/Direct3D11/ShadowMap.h>
#include <core/graphics/Direct3D11/DynamicSlotConstantBuffer.h>
#include <core/graphics/Direct3D11/InstanceBuffer.h>
#include <core/graphics/Direct3D11/VertexBuffer.h>
#include <core/graphics/Direct3D11/ObjectInstanceBuffer.h>

#include <core/graphics/Direct3D11/MsdfTextRenderer.h>

#include <common/string.h>

#include <cstddef>
#include <cstring>
#include <iostream>

// 入力レイアウト "2d" は、メッシュの頂点の中の UV の位置を決め打ちで読む（法線を読み飛ばす）。頂点の形が変わったら気づけるようにする
static_assert( offsetof( blue_sky::graphics::Vertex, TexCoord ) == core::graphics::direct_3d_11::Direct3D11::mesh_vertex_tex_coord_offset, "入力レイアウト 2d の UV の位置がメッシュの頂点と合わない" );

namespace {

/// 矩形 [left, right] 内でテキスト幅 text_w を水平配置した X 座標を返す
float align_x( float left, float right, float text_w, core::graphics::HAlign align )
{
	switch ( align )
	{
	case core::graphics::HAlign::CENTER: return ( left + right ) * 0.5f - text_w * 0.5f;
	case core::graphics::HAlign::RIGHT:  return right - text_w;
	case core::graphics::HAlign::END:    return right - text_w;		// 書く向きが分からないときは左から右として扱う
	default:                             return left;
	}
}

/// 矩形 [top, bottom] 内でテキスト高さ text_h を垂直配置した Y 座標を返す
float align_y( float top, float bottom, float text_h, core::graphics::VAlign align )
{
	switch ( align )
	{
	case core::graphics::VAlign::CENTER: return top + ( bottom - top - text_h ) * 0.5f;
	case core::graphics::VAlign::BOTTOM: return bottom - text_h;
	default:                             return top;
	}
}

} // namespace

namespace blue_sky::graphics::direct_3d_11
{

/**
 * コンストラクタ
 *
 * @param direct_3d Direct3D
 */
GraphicsManager::GraphicsManager( Direct3D* direct_3d )
	: direct_3d_( direct_3d )
	, game_render_data_( core::graphics::direct_3d_11::create_typed_constant_buffer< GameConstantBuffer >( direct_3d ) )
	, frame_render_data_( core::graphics::direct_3d_11::create_typed_constant_buffer< FrameConstantBuffer >( direct_3d, core::graphics::ConstantBufferUsage::DYNAMIC ) )				// 毎フレーム書き換える
	, frame_drawing_render_data_( core::graphics::direct_3d_11::create_typed_constant_buffer< FrameDrawingConstantBuffer >( direct_3d, core::graphics::ConstantBufferUsage::DYNAMIC ) )	// 毎フレーム書き換える
	, shared_object_render_data_( core::graphics::direct_3d_11::create_typed_constant_buffer< ObjectConstantBuffer >( direct_3d, core::graphics::ConstantBufferUsage::DYNAMIC ) )		// 描画ごとに書き換える
	, debug_axis_( new core::graphics::direct_3d_11::Axis( direct_3d ) )
{
	create_named_shader< shader::BypassShader >( "bypass" );

	direct_3d_->setup_sprite( this );

	msdf_text_renderer_ = std::make_unique< core::graphics::MsdfTextRenderer >( direct_3d_, "media/font/rounded-mplus-1p-regular.ttf" );
}

/**
 * デストラクタ
 *
 */
GraphicsManager::~GraphicsManager()
{
	
}

/**
 * 画面の幅を返す
 *
 * @return 画面の幅
 */
int GraphicsManager::get_screen_width() const
{
	return direct_3d_->get_width();
}

/**
 * 画面の高さを返す
 *
 * @return 画面の高さ
 */
int GraphicsManager::get_screen_height() const
{
	return direct_3d_->get_height();
}

std::vector< GraphicsManager::DisplayMode > GraphicsManager::get_available_display_modes() const
{
	std::vector< DisplayMode > result;

	for ( const auto& mode : direct_3d_->get_available_display_modes() )
	{
		result.push_back( { mode.width, mode.height } );
	}

	return result;
}

void GraphicsManager::set_default_viewport()
{
	direct_3d_->set_default_viewport();
}

void GraphicsManager::set_viewport( float_t x, float_t y, float_t w, float_t h, float_t min_d, float_t max_d )
{
	direct_3d_->set_viewport( x, y, w, h, min_d, max_d );
}

GraphicsManager::RenderTargetTexture* GraphicsManager::create_render_target_texture()
{
	return create_render_target_texture( PixelFormat::R8G8B8A8_UNORM );
}

GraphicsManager::RenderTargetTexture* GraphicsManager::create_render_target_texture( PixelFormat format )
{
	return new core::graphics::direct_3d_11::RenderTargetTexture( direct_3d_, format );
}

GraphicsManager::RenderTargetTexture* GraphicsManager::create_render_target_texture( PixelFormat format, const RenderTargetTextureOptions& options )
{
	return new core::graphics::direct_3d_11::RenderTargetTexture( direct_3d_, format, options );
}

GraphicsManager::BackBufferTexture* GraphicsManager::get_back_buffer_texture()
{
	return direct_3d_->get_back_buffer_texture();
}

void GraphicsManager::set_default_render_target( bool clear )
{
	direct_3d_->set_default_render_target( clear );
}


#if 0
/**
 * 指定した名前のメッシュをアンロードする
 *
 * @param name テクスチャ名
 */
void GraphicsManager::unload_mesh( const char_t* name )
{
	direct_3d_->getMeshManager()->unload( name );
}

/**
 * 全てのメッシュをアンロードする
 *
 */
void GraphicsManager::unload_mesh_all()
{
	direct_3d_->getMeshManager()->unload_all();
}
#endif

std::unique_ptr< core::graphics::ConstantBuffer > GraphicsManager::create_constant_buffer( size_t size, int slot, ConstantBufferUsage usage )
{
	return std::make_unique< core::graphics::direct_3d_11::DynamicSlotConstantBuffer >( direct_3d_, size, slot, usage );
}

std::unique_ptr< core::graphics::InstanceBuffer > GraphicsManager::create_instance_buffer()
{
	return std::make_unique< core::graphics::direct_3d_11::InstanceBuffer >( direct_3d_ );
}

std::unique_ptr< core::graphics::VertexBuffer > GraphicsManager::create_dynamic_vertex_buffer( size_t vertex_size, size_t vertex_count )
{
	return std::make_unique< core::graphics::direct_3d_11::VertexBuffer >( direct_3d_, vertex_size, vertex_count );
}

std::unique_ptr< core::graphics::VertexBuffer > GraphicsManager::create_static_vertex_buffer( size_t vertex_size, size_t vertex_count, const void* vertices )
{
	return std::make_unique< core::graphics::direct_3d_11::VertexBuffer >( direct_3d_, vertex_size, vertex_count, vertices );
}

std::unique_ptr< GraphicsManager::Texture > GraphicsManager::create_texture( PixelFormat format, uint_t width, uint_t height )
{
	return std::make_unique< core::graphics::direct_3d_11::Texture >( direct_3d_, format, width, height, false );
}

bool GraphicsManager::update_texture( Texture* texture, const void* pixels ) const
{
	ID3D11Texture2D* texture_2d = core::graphics::direct_3d_11::get_texture_2d( texture );

	// 毎フレーム呼ばれるので、理由ごとに 1 回だけログに出す
	static bool is_no_texture_logged = false;
	static bool is_unknown_format_logged = false;

	if ( ! texture_2d || ! pixels )
	{
		if ( ! is_no_texture_logged )
		{
			debug_log( "[Graphics] update_texture : 書けるテクスチャ（Direct3D 11 の 2D テクスチャ）か中身が無いので、書きません" );
			is_no_texture_logged = true;
		}
		return false;
	}

	D3D11_TEXTURE2D_DESC desc{};
	texture_2d->GetDesc( & desc );

	// UpdateSubresource で書けるのは、MSAA でない DEFAULT のテクスチャだけ（それ以外は Direct3D 11 が黙って捨てる）
	if ( desc.SampleDesc.Count > 1 || desc.Usage != D3D11_USAGE_DEFAULT )
	{
		if ( ! is_no_texture_logged )
		{
			debug_log( "[Graphics] update_texture : MSAA か DEFAULT でないテクスチャには書けないので、書きません（create_texture で作ったものを渡す）" );
			is_no_texture_logged = true;
		}
		return false;
	}

	const UINT bytes_per_pixel = core::graphics::direct_3d_11::get_bytes_per_pixel( desc.Format );

	if ( bytes_per_pixel == 0 )
	{
		if ( ! is_unknown_format_logged )
		{
			debug_log( "[Graphics] update_texture : 1 画素の大きさが分からない形式（DXGI_FORMAT " + std::to_string( static_cast< int >( desc.Format ) ) + "）なので、書きません" );
			is_unknown_format_logged = true;
		}
		return false;
	}

	const UINT row_pitch = desc.Width * bytes_per_pixel;
	direct_3d_->getImmediateContext()->UpdateSubresource( texture_2d, 0, nullptr, pixels, row_pitch, row_pitch * desc.Height );

	return true;
}

bool GraphicsManager::read_texture_rgba8( const Texture* texture, std::vector< std::uint8_t >& pixels, uint_t& width, uint_t& height ) const
{
	UINT w = 0, h = 0;

	if ( ! core::graphics::direct_3d_11::read_texture_2d_to_rgba8( direct_3d_->getDevice(), direct_3d_->getImmediateContext(), core::graphics::direct_3d_11::get_texture_2d( texture ), pixels, w, h ) )
	{
		return false;
	}

	width = w;
	height = h;

	return true;
}

bool GraphicsManager::save_texture_png( const Texture* texture, const wchar_t* file_name ) const
{
	return core::graphics::direct_3d_11::save_texture_2d_to_png( direct_3d_->getDevice(), direct_3d_->getImmediateContext(), core::graphics::direct_3d_11::get_texture_2d( texture ), file_name );
}

bool GraphicsManager::save_texture_raw( const Texture* texture, const wchar_t* file_name ) const
{
	return core::graphics::direct_3d_11::save_texture_2d_to_raw( direct_3d_->getDevice(), direct_3d_->getImmediateContext(), core::graphics::direct_3d_11::get_texture_2d( texture ), file_name );
}

/**
 * 物体ごとの定数の入れ物を作る（同じモデルの物体をまとめて描くため）
 *
 * 開発用 : 環境変数 BLUE_SKY_DEBUG_NO_INSTANCING=1 なら作らない（今までどおり 1 個ずつ描く。見た目・時間を比べるため）
 */
std::unique_ptr< core::graphics::ObjectInstanceBuffer > GraphicsManager::create_object_instance_buffer() const
{
	char buffer[ 16 ] = { };

	if ( GetEnvironmentVariableA( "BLUE_SKY_DEBUG_NO_INSTANCING", buffer, sizeof( buffer ) ) > 0 && std::strcmp( buffer, "1" ) == 0 )
	{
		std::cout << "[Instancing] BLUE_SKY_DEBUG_NO_INSTANCING=1 なので、物体を 1 個ずつ描きます" << std::endl;
		return nullptr;
	}

	return std::make_unique< core::graphics::direct_3d_11::ObjectInstanceBuffer >( direct_3d_ );
}

GraphicsManager::ShadowMap* GraphicsManager::create_shadow_map( uint_t level, uint_t size ) const
{
	return new core::graphics::direct_3d_11::ShadowMap( direct_3d_, level, size );
}

/**
 * Line を生成する
 *
 * @return Line
 */
GraphicsManager::Line* GraphicsManager::create_line()
{
	return new direct_3d_11::Line( direct_3d_, this );
}

/**
 * テクスチャをファイルから読み込む
 *
 * @param file_name テクスチャファイルパス
 * @return Texture
 */
GraphicsManager::Texture* GraphicsManager::load_texture_file( const char_t* file_path ) const
{
	return direct_3d_->load_texture( file_path );
}

GraphicsManager::Texture* GraphicsManager::load_texture_file_premultiplied( const char_t* file_path ) const
{
	return direct_3d_->load_texture_premultiplied( file_path );
}

#if 0
/**
 * 指定した名前のテクスチャをアンロードする
 *
 * @param name テクスチャ名
 */
void GraphicsManager::unload_texture( const char_t* name )
{
	direct_3d_->getTextureManager()->unload( name );
}

/**
 * 全てのテクスチャをアンロードする
 *
 */
void GraphicsManager::unload_texture_all()
{
	direct_3d_->getTextureManager()->unload_all();
}
#endif

void GraphicsManager::refresh_all_shaders()
{
	blue_sky::graphics::GraphicsManager::refresh_all_shaders();

	direct_3d_->setup_sprite( this );

#if 0
	if ( sky_box_ )
	{
		for ( int n = 0; n < sky_box_->get_shader_count(); n++ )
		{
			sky_box_->set_shader_at( n, sky_box_->create_shader( this ) );
		}
	}

	if ( ground_ )
	{
		for ( int n = 0; n < ground_->get_shader_count(); n++ )
		{
			ground_->set_shader_at( n, ground_->create_shader( this ) );
		}
	}
#endif
}

/**
 * スカイボックスを設定する
 *
 * @param name スカイボックス名
 */
void GraphicsManager::set_sky_box( const char_t* name )
{
	if ( ! sky_box_ )
	{
		sky_box_render_data_ = core::graphics::direct_3d_11::create_typed_constant_buffer< ObjectConstantBufferWithData >( direct_3d_ );
		sky_box_render_data_->data().color = Color::White;
	}

	// スカイボックスが使用しているテクスチャをクリアする（"skybox/front" のように接頭辞付きの名前で登録している）
	for ( const auto* face_name : SkyBox::face_name_list )
	{
		unload_named_texture( SkyBox::get_texture_resource_name_of( face_name ).c_str() );
	}

	sky_box_.reset( new SkyBox( name ) );
	load_mesh( sky_box_.get(), "sky-box" );
}

/**
 * スカイボックスの設定を解除する
 *
 */
void GraphicsManager::unset_sky_box()
{
	sky_box_.reset();
	sky_box_render_data_.reset();
}

/**
 * スカイボックスが現在設定されているかどうかを返す
 *
 * @return スカイボックスが現在設定されているかどうか
 */
bool GraphicsManager::is_sky_box_set() const
{
	return static_cast< bool >( sky_box_ );
}

/**
 * 地面を設定する
 *
 * @param name 地面モデル名
 */
void GraphicsManager::set_ground( const char_t* name )
{
	unset_ground();

	ground_.reset( new Ground() );
	load_mesh( ground_.get(), name );

	ground_render_data_ = core::graphics::direct_3d_11::create_typed_constant_buffer< ObjectConstantBufferWithData >( direct_3d_ );
	ground_render_data_->data().world.set_identity();
	ground_render_data_->data().color = Color::White;
}

/**
 * 地面の設定を解除する
 *
 */
void GraphicsManager::unset_ground()
{
	ground_.reset();
	ground_render_data_.reset();
}

/**
 * 環境光の色を設定する
 *
 * @param color 環境光の色
 */
void GraphicsManager::set_ambient_color( const Color& color )
{
	if ( sky_box_render_data_ )
	{
		sky_box_render_data_->data().color = color;
	}

	if ( ground_render_data_ )
	{
		ground_render_data_->data().color = color;
	}
}

/**
 * 影の色を設定する
 *
 * @param color 影の色
 */
void GraphicsManager::set_shadow_color( const Color& color )
{
	frame_drawing_render_data_->data().shadow_color = color;
}

/**
 * 影の紙テクスチャの色を設定する
 *
 * @param color 影の紙テクスチャの色
 */
void GraphicsManager::set_shadow_paper_color( const Color& color )
{
	frame_drawing_render_data_->data().shadow_paper_color = color;
}

/**
 * 手書き風表現のアクセントを設定する
 *
 * @param accent アクセント
 */
void GraphicsManager::set_drawing_accent( float_t accent )
{
	frame_drawing_render_data_->data().accent = accent;
}

/**
 * 手書き風線のタイプを設定する
 *
 * @param type 手書き風線のタイプ
 */
void GraphicsManager::set_drawing_line_type( int_t type )
{
	frame_drawing_render_data_->data().line_type = math::clamp< int >( type, 0, Line::LINE_TYPE_MAX - 1 );
}

void GraphicsManager::set_eye_position( const Vector& pos )
{
	// どこに移動しても、同じように SkyBox が表示されるようにする
	if ( sky_box_ )
	{
		sky_box_render_data_->data().world = Matrix().set_translation( pos );
	}
}

/**
 * 
 *
 */
void GraphicsManager::resolve_depth_texture() const
{
	direct_3d_->resolve_depth_texture();
}

GraphicsManager::Texture* GraphicsManager::get_depth_texture() const
{
	return direct_3d_->get_depth_texture();
}

GraphicsManager::Sprite* GraphicsManager::get_sprite() const
{
	return direct_3d_->get_sprite();
}

/**
 * 描画のセットアップを行う
 *
 */
void GraphicsManager::setup_rendering()
{
	blue_sky::GraphicsManager::setup_rendering();

	clear_pass_count();
	clear_draw_count();

	set_input_layout( "main" );

	clear_default_view();

	set_default_render_target();
	set_default_viewport();

	update_constant_buffers();
}

/**
 * 名前を指定して InputLayout を取得する
 *
 * @param InputLayout の名前
 * @return InputLayout
 */
const GraphicsManager::InputLayout* GraphicsManager::get_input_layout( const char_t* name ) const
{
	return direct_3d_->get_input_layout( name );
}

/**
 * 名前を指定して EffectTechnique を取得する
 *
 * @param EffectTechnique の名前
 * @return EffectTechnique
 */
GraphicsManager::EffectTechnique* GraphicsManager::get_effect_technique( const char_t* name ) const
{
	return direct_3d_->get_effect()->get_technique( name );
}

/**
 * 入力レイアウトを指定する
 *
 */
void GraphicsManager::set_input_layout( const char_t* name ) const
{
	direct_3d_->set_input_layout( name );
}

/**
 * 入力レイアウトを指定する
 *
 */
void GraphicsManager::set_input_layout( const InputLayout* input_layout ) const
{
	direct_3d_->set_input_layout( static_cast< const core::graphics::direct_3d_11::InputLayout* >( input_layout ) );
}

/**
 * プリミティブトポロジーを指定する
 *
 * @param primitive_topology プリミティブトポロジー
 */
void GraphicsManager::set_primitive_topology( PrimitiveTopology primitive_topology ) const
{
	direct_3d_->getImmediateContext()->IASetPrimitiveTopology( core::graphics::direct_3d_11::to_d3d_primitive_topology( primitive_topology ) );
}

/**
 * デプスステンシルを設定する
 *
 */
void GraphicsManager::set_depth_stencil() const
{
	direct_3d_->set_default_render_target( true );
}

/**
 * デプスステンシルの設定を解除する
 *
 */
void GraphicsManager::unset_depth_stencil() const
{
	direct_3d_->set_default_render_target( false );
}

/**
 * 指定したテクニックの全てのパスでレンダリング処理を実行する
 *
 * @param technique_name テクニック名
 * @param function レンダリング処理
 */
void GraphicsManager::render_technique( const char_t* technique_name, const std::function< void() >& function ) const
{
	const auto* technique = direct_3d_->get_effect()->get_technique( technique_name );
	
	if ( ! technique )
	{
		return;
	}

	render_technique( technique, function );
}

/**
 * 指定したテクニックの全てのパスでレンダリング処理を実行する
 *
 * @param technique テクニック
 * @param function レンダリング処理
 */
void GraphicsManager::render_technique( const EffectTechnique* technique, const std::function< void() >& function ) const
{
	// Sprite が溜めている四角形を先に描く（描く順番を保つ。中で Sprite を描く場合は、Sprite が自分の描き方で溜め直す）
	get_sprite()->flush();

	for ( const auto& pass : technique->get_pass_list() )
	{
		pass->apply();

		function();

		count_pass();
	}
}

/**
 * 背景 ( スカイボックス・地面 ) を描画する
 *
 */
void GraphicsManager::render_background() const
{
	// ground
	if ( ground_ )
	{
		ground_render_data_->update();
		set_current_object_constant_buffer( ground_render_data_.get() );
		ground_->render();
	}

	// sky box
	if ( sky_box_ )
	{
		sky_box_render_data_->update();
		set_current_object_constant_buffer( sky_box_render_data_.get() );
		sky_box_->render();
	}
}

/**
 * 矩形内に文字列を描画する（TextStyle の h_align / v_align に従う）
 */
void GraphicsManager::draw_text( float_t left, float_t top, float_t right, float_t bottom, const char_t* text, const Color& color ) const
{
	core::graphics::TextStyle style;
	style.text_color = color;
	draw_text( left, top, right, bottom, text, style );
}

void GraphicsManager::draw_text( float_t left, float_t top, float_t right, float_t bottom, const char_t* text, const core::graphics::TextStyle& style ) const
{
	if ( ! msdf_text_renderer_ || ! msdf_text_renderer_->is_ready() )
	{
		return;
	}

	core::graphics::TextStyle resolved = style;
	if ( resolved.font_size == 0.f )
	{
		resolved.font_size = default_font_size_;
	}

	// 配置に要るときだけ測る（左寄せなら幅、上寄せなら高さは要らない。以前は描く前に必ず 2 回走査していた）
	const bool need_w = resolved.h_align != core::graphics::HAlign::LEFT && resolved.h_align != core::graphics::HAlign::START;
	const bool need_h = resolved.v_align != core::graphics::VAlign::TOP;
	float_t text_w = need_w ? msdf_text_renderer_->measure_text_width( text, resolved.font_size ) : 0.f;
	float_t text_h = need_h ? msdf_text_renderer_->measure_text_height( text, resolved.font_size ) : 0.f;
	float_t x = align_x( left, right, text_w, resolved.h_align );
	float_t y = align_y( top, bottom, text_h, resolved.v_align );

	get_sprite()->flush();		// 先に描いた Sprite が文字の下になるように
	msdf_text_renderer_->draw_text( x, y, text, resolved );
	msdf_text_renderer_->flush();
}

void GraphicsManager::queue_text( float_t left, float_t top, float_t right, float_t bottom, const char_t* text, const core::graphics::TextStyle& style ) const
{
	get_sprite()->flush();		// 先に描いた Sprite が文字の下になるように

	if ( ! msdf_text_renderer_ || ! msdf_text_renderer_->is_ready() )
	{
		return;
	}

	core::graphics::TextStyle resolved = style;
	if ( resolved.font_size == 0.f )
	{
		resolved.font_size = default_font_size_;
	}

	const bool need_w = resolved.h_align != core::graphics::HAlign::LEFT && resolved.h_align != core::graphics::HAlign::START;
	const bool need_h = resolved.v_align != core::graphics::VAlign::TOP;
	const float_t text_w = need_w ? msdf_text_renderer_->measure_text_width( text, resolved.font_size ) : 0.f;
	const float_t text_h = need_h ? msdf_text_renderer_->measure_text_height( text, resolved.font_size ) : 0.f;

	msdf_text_renderer_->draw_text( align_x( left, right, text_w, resolved.h_align ), align_y( top, bottom, text_h, resolved.v_align ), text, resolved );
}

void GraphicsManager::start_texture_load_async( const string_t& file_path, std::function< void( Texture* ) > on_created )
{
	if ( ! async_loader_ )
	{
		async_loader_ = std::make_unique< core::AsyncLoader >();
	}

	using DecodedImage = core::graphics::direct_3d_11::Direct3D11::DecodedImage;

	async_loader_->enqueue< std::shared_ptr< DecodedImage > >(
		// 作業スレッド : ファイルの読み込みと展開（GPU に触れない）
		[file_path] () -> std::shared_ptr< DecodedImage >
		{
			try
			{
				return std::make_shared< DecodedImage >( core::graphics::direct_3d_11::Direct3D11::decode_image_premultiplied( file_path.c_str() ) );
			}
			catch ( ... )
			{
				return nullptr;
			}
		},
		// メインスレッド : テクスチャを作る
		[this, file_path, on_created] ( std::shared_ptr< DecodedImage > image )
		{
			Texture* texture = nullptr;

			if ( image )
			{
				try
				{
					texture = direct_3d_->create_texture_from_image( * image, file_path.c_str() );
				}
				catch ( ... )
				{
					texture = nullptr;
				}
			}

			if ( ! texture )
			{
				debug_log( "[Graphics] 画像を別スレッドで読み込めませんでした: " + file_path );
			}

			on_created( texture );
		} );
}

float_t GraphicsManager::get_render_target_width() const
{
	return direct_3d_->get_2d_space().width;
}

float_t GraphicsManager::get_render_target_height() const
{
	return direct_3d_->get_2d_space().height;
}

void GraphicsManager::dispatch_async_loads()
{
	if ( async_loader_ )
	{
		async_loader_->dispatch_completed();
	}
}

size_t GraphicsManager::get_async_load_count() const
{
	return async_loader_ ? async_loader_->get_pending_count() : 0;
}

bool GraphicsManager::save_glyph_atlas( const wchar_t* file_name ) const
{
	if ( ! msdf_text_renderer_ || ! msdf_text_renderer_->get_atlas() )
	{
		return false;
	}

	return core::graphics::direct_3d_11::save_texture_2d_to_png( direct_3d_->getDevice(), direct_3d_->getImmediateContext(), msdf_text_renderer_->get_atlas()->get_texture(), file_name );
}

core::graphics::TextRenderer* GraphicsManager::get_text_renderer() const
{
	return msdf_text_renderer_.get();
}

void GraphicsManager::flush_text() const
{
	if ( msdf_text_renderer_ )
	{
		msdf_text_renderer_->flush();
	}
}

void GraphicsManager::draw_text( float_t left, float_t top, float_t right, float_t bottom, const wchar_t* text, const core::graphics::TextStyle& style ) const
{
	if ( ! msdf_text_renderer_ || ! msdf_text_renderer_->is_ready() )
	{
		return;
	}

	core::graphics::TextStyle resolved = style;
	if ( resolved.font_size == 0.f )
	{
		resolved.font_size = default_font_size_;
	}

	// 配置に要るときだけ測る（左寄せなら幅、上寄せなら高さは要らない。以前は描く前に必ず 2 回走査していた）
	const bool need_w = resolved.h_align != core::graphics::HAlign::LEFT && resolved.h_align != core::graphics::HAlign::START;
	const bool need_h = resolved.v_align != core::graphics::VAlign::TOP;
	float_t text_w = need_w ? msdf_text_renderer_->measure_text_width( text, resolved.font_size ) : 0.f;
	float_t text_h = need_h ? msdf_text_renderer_->measure_text_height( text, resolved.font_size ) : 0.f;
	float_t x = align_x( left, right, text_w, resolved.h_align );
	float_t y = align_y( top, bottom, text_h, resolved.v_align );

	get_sprite()->flush();		// 先に描いた Sprite が文字の下になるように
	msdf_text_renderer_->draw_text( x, y, text, resolved );
	msdf_text_renderer_->flush();
}

/**
 * テキストの描画高さを取得する
 *
 * @param text 文字列
 * @param width 描画領域の幅
 * @param height 描画領域の高さ
 * @return テキストの描画高さ
 */
float_t GraphicsManager::get_text_height( const char_t* text, float_t, float_t ) const
{
	if ( msdf_text_renderer_ && msdf_text_renderer_->is_ready() )
	{
		return msdf_text_renderer_->measure_text_height( text, default_font_size_ );
	}

	return 0.f;
}

float_t GraphicsManager::get_text_height( const wchar_t* text, float_t, float_t ) const
{
	if ( msdf_text_renderer_ && msdf_text_renderer_->is_ready() )
	{
		return msdf_text_renderer_->measure_text_height( text, default_font_size_ );
	}

	return 0.f;
}

float_t GraphicsManager::measure_text_width( const char_t* text, float_t font_size ) const
{
	if ( ! text || ! msdf_text_renderer_ || ! msdf_text_renderer_->is_ready() )
	{
		return 0.f;
	}

	return msdf_text_renderer_->measure_text_width( text, font_size > 0.f ? font_size : default_font_size_ );
}

float_t GraphicsManager::measure_text_line_height( float_t font_size ) const
{
	if ( ! msdf_text_renderer_ || ! msdf_text_renderer_->is_ready() )
	{
		return 0.f;
	}

	return msdf_text_renderer_->measure_text_height( "", font_size > 0.f ? font_size : default_font_size_ );
}

/**
 * 画面の中央に文字列を描画する
 *
 * @param text 文字列
 * @param color 色
 */
void GraphicsManager::draw_text_at_center( const char_t* text, const Color& color ) const
{
	if ( ! msdf_text_renderer_ || ! msdf_text_renderer_->is_ready() )
	{
		return;
	}

	core::graphics::TextStyle style;
	style.text_color = color;
	style.font_size = default_font_size_;

	float text_w = msdf_text_renderer_->measure_text_width( text, style.font_size );
	float_t x = static_cast< float_t >( direct_3d_->get_width() ) * 0.5f - text_w * 0.5f;
	float_t y = static_cast< float_t >( direct_3d_->get_height() ) * 0.5f - style.font_size * 0.5f;

	get_sprite()->flush();
	msdf_text_renderer_->draw_text( x, y, text, style );
	msdf_text_renderer_->flush();
}

void GraphicsManager::reload_font( const char* font_path )
{
	if ( msdf_text_renderer_ )
	{
		msdf_text_renderer_->reload_font( font_path );
	}
}

/**
 * デバッグ用の軸を描画する
 *
 */
void GraphicsManager::render_debug_axis_model() const
{
	debug_axis_->render();
}

/**
 * Bullet デバッグ 描画をクリアする
 * Bullet の更新を行う前に毎フレーム呼び出す必要がある
 *
 */
void GraphicsManager::clear_debug_bullet() const
{
	if ( bullet_debug_draw_ ) { bullet_debug_draw_->clear(); }
}

/**
 * Bullet デバッグ 描画を行う
 *
 */
void GraphicsManager::render_debug_bullet() const
{
	set_input_layout( "pos_color" );

	render_technique( "|bullet", [this]
	{
		get_game_render_data()->bind_to_vs();
		get_frame_render_data()->bind_to_vs();

		if ( bullet_debug_draw_ ) { bullet_debug_draw_->render(); }
	} );
}

/**
 * デフォルトビューをクリアする
 *
 * @param color クリア色
 */
void GraphicsManager::clear_default_view( const Color& color )
{
	direct_3d_->clear_default_view( color );
}

/**
 * レンダーターゲットを解除する
 *
 */
void GraphicsManager::unset_render_target()
{
	direct_3d_->unset_render_target();
}

} // namespace blue_sky::graphics::direct_3d_11