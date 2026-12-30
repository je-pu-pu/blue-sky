#include "StyleLab.h"
#include "StyleObjects.h"

#include <blue_sky/ecs/system/ObjectRenderDataSystem.h>
#include <blue_sky/graphics/GraphicsManager.h>
#include <blue_sky/graphics/stroke/BrushTile.h>
#include <blue_sky/graphics/stroke/StrokeRenderer.h>
#include <blue_sky/DebugLog.h>

#include <core/graphics/PixelFormat.h>
#include <core/graphics/RenderTargetTexture.h>
#include <core/graphics/Shader.h>
#include <core/graphics/Texture.h>

#include <imgui.h>

#include <algorithm>
#include <vector>

namespace blue_sky::graphics
{

namespace
{

/// 本編の物体（ObjectRenderDataSystem が持つ一覧）
class SceneStyleObjects : public StyleObjects
{
	GraphicsManager* graphics_manager_;

public:
	explicit SceneStyleObjects( GraphicsManager* graphics_manager ) : graphics_manager_( graphics_manager ) { }

	void render_normal_depth( ObjectLayer layer ) override { graphics_manager_->render_objects_normal_depth( layer ); }

	void for_each_stroke_object( const std::function< void( const StrokeObject& ) >& function, ObjectLayer layer ) override
	{
		graphics_manager_->render_objects_with( [&] ( const Model* model, const core::Transform& transform )
		{
			if ( ! model->is_skin_mesh() )
			{
				function( { model->get_mesh(), Vector( 1.f, 1.f, 1.f ), ecs::ObjectRenderDataSystem::make_world_matrix( transform ), graphics_manager_->get_current_object_constant_buffer() } );
			}
		}, layer );
	}
};

} // namespace

std::optional< StyleLab::Mode > StyleLab::parse_mode( const string_t& name )
{
	if ( name == "pencil" ) { return Mode::Pencil; }
	if ( name == "ink" ) { return Mode::Ink; }
	if ( name == "watercolor" ) { return Mode::Watercolor; }
	if ( name == "pencil_detail" ) { return Mode::PencilDetail; }
	if ( name == "ink_detail" ) { return Mode::InkDetail; }
	if ( name == "watercolor_detail" ) { return Mode::WatercolorDetail; }
	if ( name == "paint" ) { return Mode::Paint; }
	if ( name == "focus" ) { return Mode::Focus; }
	if ( name == "stroke" ) { return Mode::Stroke; }
	if ( name == "stroke_lag" ) { return Mode::StrokeLag; }
	if ( name == "stroke_watercolor" ) { return Mode::StrokeWatercolor; }
	if ( name == "stroke_outline" ) { return Mode::StrokeOutline; }
	if ( name == "none" ) { return Mode::None; }

	return std::nullopt;
}

const char_t* StyleLab::get_mode_name( Mode mode )
{
	switch ( mode )
	{
		case Mode::Pencil:		return "鉛筆・ペンの線画に薄い塗り";
		case Mode::Ink:			return "インクの線と平らな塗り";
		case Mode::Watercolor:	return "水彩";
		case Mode::PencilDetail:		return "鉛筆（テクスチャの細部を残す）";
		case Mode::InkDetail:			return "インク（テクスチャの細部を残す）";
		case Mode::WatercolorDetail:	return "水彩（テクスチャの細部を残す）";
		case Mode::Paint:				return "筆で塗る";
		case Mode::Focus:				return "描き込みの濃淡";
		case Mode::Stroke:				return "筆を 1 本ずつ描く";
		case Mode::StrokeLag:			return "筆を 1 本ずつ描く ＋ 手の遅れ";
		case Mode::StrokeWatercolor:	return "筆を 1 本ずつ描く（水彩）";
		case Mode::StrokeOutline:		return "筆を 1 本ずつ描く（太い輪郭）";
		default:				return "なし";
	}
}

StyleLab::Mode StyleLab::get_next_mode( Mode mode )
{
	switch ( mode )
	{
		case Mode::None:				return Mode::Pencil;
		case Mode::Pencil:				return Mode::PencilDetail;
		case Mode::PencilDetail:		return Mode::Ink;
		case Mode::Ink:					return Mode::InkDetail;
		case Mode::InkDetail:			return Mode::Watercolor;
		case Mode::Watercolor:			return Mode::WatercolorDetail;
		case Mode::WatercolorDetail:	return Mode::Paint;
		case Mode::Paint:				return Mode::Focus;
		case Mode::Focus:				return Mode::Stroke;
		case Mode::Stroke:				return Mode::StrokeLag;
		case Mode::StrokeLag:			return Mode::StrokeWatercolor;
		default:						return Mode::None;
	}
}

StyleLab::StyleLab( GraphicsManager* graphics_manager )
	: graphics_manager_( graphics_manager )
{

}

StyleLab::~StyleLab()
{

}

core::graphics::Shader* StyleLab::get_style_shader() const
{
	return graphics_manager_->get_shader( "post_effect_style" );
}

namespace
{

/// 表現ごとの値（替えたときに入れる。調整の窓で変えた値は、表現を替えると戻る）
struct Preset
{
	const char_t* name;
	float_t value;
};

const std::vector< Preset >& get_presets( StyleLab::Mode mode )
{
	static const std::vector< Preset > pencil = {
		{ "line_width", 1.5f }, { "line_strength", 0.9f }, { "color_edge", 0.2f }, { "fill_strength", 0.7f }, { "paper_white", 0.f },
		{ "hatch_strength", 1.f }, { "region_radius", 30.f }, { "detail", 0.1f }, { "saturation", 1.f }, { "tone_bias", 0.12f },
	};
	static const std::vector< Preset > ink = {
		{ "line_width", 2.f }, { "line_strength", 1.f }, { "color_edge", 0.f }, { "region_radius", 45.f },
		{ "levels", 3.f }, { "detail", 0.f }, { "saturation", 1.3f }, { "tone_bias", 0.f },
	};
	static const std::vector< Preset > watercolor = {
		{ "line_strength", 0.7f }, { "color_edge", 0.1f }, { "fill_strength", 0.8f }, { "region_radius", 36.f },
		{ "bleed", 7.f }, { "edge_darken", 0.8f }, { "granulation", 0.5f }, { "detail", 0.05f }, { "saturation", 1.4f }, { "tone_bias", 0.f },
	};
	// テクスチャの細部を残す版 : 塗りに元の絵をそのまま使い（detail 1）、模様を線として描き起こす（color_edge を強く）
	static const std::vector< Preset > pencil_detail = {
		{ "line_width", 1.5f }, { "line_strength", 0.9f }, { "color_edge", 0.75f }, { "fill_strength", 0.7f }, { "paper_white", 0.f },
		{ "hatch_strength", 0.9f }, { "region_radius", 30.f }, { "detail", 1.f }, { "saturation", 0.9f }, { "tone_bias", 0.05f },
	};
	static const std::vector< Preset > ink_detail = {
		{ "line_width", 2.f }, { "line_strength", 1.f }, { "color_edge", 0.8f }, { "region_radius", 45.f },
		{ "levels", 3.f }, { "detail", 1.f }, { "saturation", 1.3f }, { "tone_bias", 0.f },
	};
	static const std::vector< Preset > watercolor_detail = {
		{ "line_strength", 0.7f }, { "color_edge", 0.5f }, { "fill_strength", 0.8f }, { "region_radius", 36.f },
		{ "bleed", 3.f }, { "edge_darken", 0.8f }, { "granulation", 0.5f }, { "detail", 0.75f }, { "saturation", 1.3f }, { "tone_bias", 0.f },
	};
	static const std::vector< Preset > paint = {
		{ "line_width", 1.5f }, { "line_strength", 0.75f }, { "color_edge", 0.f }, { "region_radius", 30.f },
		{ "stroke_size", 10.f }, { "detail", 0.f }, { "saturation", 1.2f }, { "tone_bias", 0.f },
	};
	static const std::vector< Preset > focus = {
		{ "line_width", 1.5f }, { "line_strength", 0.9f }, { "color_edge", 0.9f }, { "region_radius", 36.f },
		{ "stroke_size", 12.f }, { "detail", 0.5f }, { "saturation", 1.15f }, { "tone_bias", 0.f },
	};
	// 遊びながら作った値（2026-12-30）。揺れを大きく遅く、下塗りを大きな筆と濃い色にする
	static const std::vector< Preset > stroke_outline = {
		{ "line_width", 0.5f }, { "line_strength", 1.f }, { "color_edge", 0.f }, { "region_radius", 2.f }, { "stroke_size", 40.f }, { "detail", 0.f },
		{ "saturation", 2.f }, { "tone_bias", 0.5f }, { "boil_fps", 2.855f }, { "boil_amount", 2.082f },
		{ "depth_threshold", 0.001f }, { "normal_threshold", 0.01f }, { "paper_grain", 3.f },
	};
	static const std::vector< Preset > none;

	switch ( mode )
	{
		case StyleLab::Mode::Pencil:		return pencil;
		case StyleLab::Mode::Ink:			return ink;
		case StyleLab::Mode::Watercolor:	return watercolor;
		case StyleLab::Mode::PencilDetail:		return pencil_detail;
		case StyleLab::Mode::InkDetail:			return ink_detail;
		case StyleLab::Mode::WatercolorDetail:	return watercolor_detail;
		case StyleLab::Mode::Stroke:
		case StyleLab::Mode::StrokeLag:
		case StyleLab::Mode::StrokeWatercolor:	// 空と地面・下塗りに使う
		case StyleLab::Mode::Paint:				return paint;
		case StyleLab::Mode::Focus:				return focus;
		case StyleLab::Mode::StrokeOutline:		return stroke_outline;
		default:							return none;
	}
}

/// 筆の値のうち、「太い輪郭」だけが既定から変えるもの
struct StrokePreset
{
	float_t stroke::StrokeConstantBufferData::* member;
	float_t value;
};

constexpr StrokePreset STROKE_OUTLINE_PRESETS[] = {
	{ & stroke::StrokeConstantBufferData::width, 5.f },
	{ & stroke::StrokeConstantBufferData::max_shift, 5.f },
	{ & stroke::StrokeConstantBufferData::boil, 1.781f },
	{ & stroke::StrokeConstantBufferData::boil_rate, 5.721f },
	{ & stroke::StrokeConstantBufferData::line_width, 8.f },
	{ & stroke::StrokeConstantBufferData::line_darkness, 0.735f },
	{ & stroke::StrokeConstantBufferData::dry, 1.f },
	{ & stroke::StrokeConstantBufferData::color_jitter, 0.596f },
	{ & stroke::StrokeConstantBufferData::vividness, 1.258f },
	{ & stroke::StrokeConstantBufferData::grass, 1.f },
	{ & stroke::StrokeConstantBufferData::overshoot, 1.f },
	{ & stroke::StrokeConstantBufferData::overshoot_size, 5.f },
	{ & stroke::StrokeConstantBufferData::fill_overshoot, 0.538f },
	{ & stroke::StrokeConstantBufferData::beat_strength, 3.f },
};

/// 調整の窓に出す、style.hlsl の値の名前（窓の中の筆の項目と同じ名前があるので、## の後ろで区別する）
struct ParameterLabel
{
	const char_t* name;
	const char_t* label;
	bool is_used_by_stroke;		///< 「筆を 1 本ずつ」の下塗り（stroke.hlsl の stroke_under_paint）でも使うか
};

constexpr ParameterLabel PARAMETER_LABELS[] = {
	{ "stroke_size",		"筆の幅（画素）##style",				true },
	{ "region_radius",		"面の色をぼかす範囲（画素）##style",	true },
	{ "line_width",			"線の太さ（画素）##style",				true },
	{ "line_strength",		"線の濃さ##style",						true },
	{ "color_edge",			"模様から拾う線の濃さ##style",			false },
	{ "depth_threshold",	"輪郭とみなす奥行きの差##style",		true },
	{ "normal_threshold",	"折れ目とみなす向きの差##style",		true },
	{ "fill_strength",		"塗りの濃さ##style",					false },
	{ "hatch_spacing",		"斜線の間隔（画素）##style",			false },
	{ "hatch_strength",		"斜線の濃さ##style",					false },
	{ "levels",				"陰の段の数（インク）##style",			false },
	{ "bleed",				"にじみ（水彩）##style",				false },
	{ "edge_darken",		"縁にたまる濃さ（水彩）##style",		false },
	{ "granulation",		"絵の具の粒（水彩）##style",			false },
	{ "detail",				"細かい模様を残す量##style",			false },
	{ "saturation",			"彩度##style",							true },
	{ "tone_bias",			"陰の寄せ方（+ で暗く）##style",		true },
	{ "paper_grain",		"紙の目の濃さ##style",					true },
	{ "paper_white",		"紙の白を見せる量（鉛筆）##style",		false },
	{ "boil_amount",		"揺れの大きさ##style",					true },
	{ "boil_fps",			"1 秒に描き直す回数##style",			true },
};

/// style.hlsl の表現の番号（StyleMode）。細部を残す版は、同じ表現を値だけ替えて使う
int get_shader_mode( StyleLab::Mode mode )
{
	switch ( mode )
	{
		case StyleLab::Mode::Ink:
		case StyleLab::Mode::InkDetail:			return 1;
		case StyleLab::Mode::Watercolor:
		case StyleLab::Mode::WatercolorDetail:	return 2;
		case StyleLab::Mode::Stroke:
		case StyleLab::Mode::StrokeLag:
		case StyleLab::Mode::StrokeWatercolor:
		case StyleLab::Mode::StrokeOutline:
		case StyleLab::Mode::Paint:				return 3;
		case StyleLab::Mode::Focus:				return 4;
		default:								return 0;
	}
}

} // namespace

void StyleLab::set_mode( Mode mode )
{
	const bool is_outline_changed = ( mode_ == Mode::StrokeOutline ) != ( mode == Mode::StrokeOutline );
	mode_ = mode;

	if ( auto* shader = get_style_shader() )
	{
		shader->set_float( "mode", static_cast< float_t >( get_shader_mode( mode_ ) ) );

		// 前の表現だけが変えた値（揺れ・紙の目など）を残さない
		for ( const auto& info : * shader->get_parameter_info_list() )
		{
			if ( info.default_value && std::ranges::any_of( PARAMETER_LABELS, [&] ( const auto& label ) { return info.name == label.name; } ) )
			{
				shader->set_float( info.name.c_str(), * info.default_value );
			}
		}

		for ( const auto& preset : get_presets( mode_ ) )
		{
			shader->set_float( preset.name, preset.value );
		}
	}

	if ( is_stroke_mode() )
	{
		if ( ! stroke_renderer_ )
		{
			stroke_renderer_ = std::make_unique< stroke::StrokeRenderer >( graphics_manager_ );

			const auto tile = stroke::BrushTile::build();
			brush_tile_texture_ = graphics_manager_->create_texture( core::graphics::PixelFormat::R8G8B8A8_UNORM, stroke::BrushTile::WIDTH, stroke::BrushTile::HEIGHT );
			graphics_manager_->update_texture( brush_tile_texture_.get(), tile.pixels.data() );
		}

		stroke_renderer_->get_data().lag = mode_ == Mode::StrokeLag ? 1.8f : 0.f;
		stroke_renderer_->get_data().medium = mode_ == Mode::StrokeWatercolor ? 1.f : 0.f;
	}

	// 太い輪郭をやめたら、どの表現へ移るときも、筆の値を既定に戻す
	if ( stroke_renderer_ && is_outline_changed )
	{
		const stroke::StrokeConstantBufferData usual;

		for ( const auto& preset : STROKE_OUTLINE_PRESETS )
		{
			stroke_renderer_->get_data().*preset.member = mode_ == Mode::StrokeOutline ? preset.value : usual.*preset.member;
		}
	}

	debug_log( string_t( "[StyleLab] 表現 : " ) + get_mode_name( mode_ ) );
}

void StyleLab::set_mode_by_name( const string_t& name )
{
	const auto mode = parse_mode( name );

	if ( ! mode )
	{
		debug_log( "[StyleLab] BLUE_SKY_STYLE の値を知らないので、表現を掛けません（pencil・ink・watercolor・pencil_detail・ink_detail・watercolor_detail・paint・focus・stroke・stroke_lag・stroke_watercolor・stroke_outline・none）: " + name );
		return;
	}

	set_mode( * mode );
}

void StyleLab::on_function_key_down( int key )
{
	if ( key == 6 )
	{
		set_mode( get_next_mode( mode_ ) );
	}
	else if ( key == 7 )
	{
		toggle_gui();
	}
}

void StyleLab::begin()
{
	if ( auto* target = get_input_target() )
	{
		// 深度は画面と同じものを使う（set_render_target は同じ深度を結ぶ）
		graphics_manager_->set_render_target( target );
	}
}

core::graphics::RenderTarget* StyleLab::get_input_target()
{
	if ( ! is_enabled() )
	{
		return nullptr;
	}

	// 使うときに初めて作る（切ったままなら作らない）。大きさは作った時点の画面に合わせる
	if ( ! color_texture_ )
	{
		color_texture_.reset( graphics_manager_->create_render_target_texture() );
		normal_depth_texture_.reset( graphics_manager_->create_render_target_texture( core::graphics::PixelFormat::R16G16B16A16_FLOAT ) );
	}

	color_texture_->clear( Color( 0.f, 0.f, 0.f, 1.f ) );
	return color_texture_.get();
}

void StyleLab::end()
{
	SceneStyleObjects objects( graphics_manager_ );
	end( objects );
}

void StyleLab::end( StyleObjects& objects )
{
	if ( ! is_enabled() || ! color_texture_ )
	{
		return;
	}

	auto* style_shader = get_style_shader();

	// 法線と深度 : メインのパスの深度を使い回して、見えている面だけを書く（何も描いていない所は 0 のまま）
	normal_depth_texture_->clear( Color( 0.f, 0.f, 0.f, 0.f ) );
	graphics_manager_->set_render_target( normal_depth_texture_.get() );
	objects.render_normal_depth( ObjectLayer::ALL );

	// 水彩 : 背景でない物（アイテム・敵など）の印。同じく見えている面だけを書く
	if ( is_stroke_mode() && stroke_renderer_ && stroke_renderer_->get_data().medium > 0.5f )
	{
		if ( ! foreground_texture_ )
		{
			foreground_texture_.reset( graphics_manager_->create_render_target_texture( core::graphics::PixelFormat::R16G16B16A16_FLOAT ) );
		}

		foreground_texture_->clear( Color( 0.f, 0.f, 0.f, 0.f ) );
		graphics_manager_->set_render_target( foreground_texture_.get() );
		objects.render_normal_depth( ObjectLayer::FOREGROUND );
	}

	if ( ! style_shader )
	{
		// シェーダーが無い（読み込みに失敗した）ときは、色をそのまま出す
		graphics_manager_->render_post_effect( color_texture_.get() );
		graphics_manager_->set_default_render_target();
		return;
	}

	if ( is_stroke_mode() )
	{
		render_strokes( objects );

		// 後で深度を使う物のために、筆の深度を物体の深度に戻す（色の描き先は、使い終わった法線と深度のテクスチャ）
		graphics_manager_->set_render_target( normal_depth_texture_.get() );
		objects.restore_depth();
		graphics_manager_->set_default_render_target();
		return;
	}

	// 表現を掛けて画面へ。終わったら前のポストエフェクトのシェーダーに戻す
	auto* previous_shader = graphics_manager_->get_post_effect_shader();

	style_shader->set_texture_at( 1, normal_depth_texture_->resolve_for_sampling() );
	graphics_manager_->set_post_effect_shader( style_shader );
	graphics_manager_->render_post_effect( color_texture_.get() );
	graphics_manager_->set_post_effect_shader( previous_shader );

	style_shader->set_texture_at( 1, nullptr );

	graphics_manager_->set_default_render_target();
}

/// 下塗りを画面に出し、その上に筆を 1 本ずつ描く
/**
 * 水彩 : 大きな面はにじみと色のたまりで、細部は細かい書き込みで描く
 *
 * 1. 下塗りと面を塗る筆を、濡れた絵の具の層（wash_textures_。a は濡れ具合）に描く
 * 2. にじみの計算を繰り返す（濡れた所どうしで色が流れて混ざり、流れの先に絵の具がたまる。届く距離は回ごとに倍にする）
 * 3. 仕上げで画面へ（元の絵の模様の線と、暗い所の斜線を書き込む）
 * 4. 輪郭の線と丸まる筆を重ねる
 */
void StyleLab::render_watercolor_strokes( StyleObjects& objects, core::graphics::Texture* color, core::graphics::Texture* normal_depth, core::graphics::Texture* foreground, core::graphics::Shader* under_shader )
{
	auto* flow_shader = graphics_manager_->get_shader( "post_effect_stroke_watercolor_flow" );
	auto* finish_shader = graphics_manager_->get_shader( "post_effect_stroke_watercolor_finish" );

	if ( ! flow_shader || ! finish_shader )
	{
		return;
	}

	if ( ! wash_textures_[ 0 ] )
	{
		for ( auto& texture : wash_textures_ )
		{
			texture.reset( graphics_manager_->create_render_target_texture( core::graphics::PixelFormat::R16G16B16A16_FLOAT ) );
		}
	}

	// 1. 下塗り → 面を塗る筆
	under_shader->set_texture_at( 1, normal_depth );
	under_shader->set_texture_at( 2, brush_tile_texture_.get() );
	under_shader->set_texture_at( 5, foreground );
	graphics_manager_->set_post_effect_shader( under_shader );
	graphics_manager_->render_post_effect( color_texture_.get(), wash_textures_[ 0 ].get() );
	under_shader->set_texture_at( 1, nullptr );
	under_shader->set_texture_at( 2, nullptr );
	under_shader->set_texture_at( 5, nullptr );

	graphics_manager_->set_render_target( wash_textures_[ 0 ].get() );
	stroke_renderer_->render( objects, color, normal_depth, stroke::StrokeRenderer::FILL, ObjectLayer::BACKGROUND );

	// 2. にじみ : 紙の上の絵の具（前のフレームから引き継ぐ）を、今の視点の位置へ引き寄せてから流す。1 フレームに 2 回
	// 画面の大きさが変わったら、前のフレームの絵の具は引き継がずに置き直す（テクスチャは描き先にするときに作り直される）
	if ( flow_textures_[ 0 ] && ( flow_textures_[ flow_current_ ]->get_width() != color->get_width() || flow_textures_[ flow_current_ ]->get_height() != color->get_height() ) )
	{
		is_flow_ready_ = false;
	}

	if ( ! flow_textures_[ 0 ] )
	{
		for ( auto& texture : flow_textures_ )
		{
			texture.reset( graphics_manager_->create_render_target_texture( core::graphics::PixelFormat::R16G16B16A16_FLOAT ) );
		}

		is_flow_ready_ = false;
	}

	static constexpr int FLOW_STEPS = 2;

	graphics_manager_->set_post_effect_shader( flow_shader );
	flow_shader->set_texture_at( 1, normal_depth );
	flow_shader->set_texture_at( 4, wash_textures_[ 0 ]->resolve_for_sampling() );
	flow_shader->set_texture_at( 5, foreground );

	for ( int step = 0; step < FLOW_STEPS; ++step )
	{
		stroke_renderer_->set_flow_step( step, ! is_flow_ready_ );
		graphics_manager_->render_post_effect( flow_textures_[ flow_current_ ].get(), flow_textures_[ 1 - flow_current_ ].get() );
		flow_current_ = 1 - flow_current_;
		is_flow_ready_ = true;
	}

	flow_shader->set_texture_at( 1, nullptr );
	flow_shader->set_texture_at( 4, nullptr );
	flow_shader->set_texture_at( 5, nullptr );
	stroke_renderer_->set_flow_step( 0, false );

	// 3. 仕上げ（細かい書き込み）
	finish_shader->set_texture_at( 1, normal_depth );
	finish_shader->set_texture_at( 3, color );
	finish_shader->set_texture_at( 5, foreground );
	graphics_manager_->set_post_effect_shader( finish_shader );
	graphics_manager_->render_post_effect( flow_textures_[ flow_current_ ].get() );
	finish_shader->set_texture_at( 1, nullptr );
	finish_shader->set_texture_at( 3, nullptr );
	finish_shader->set_texture_at( 5, nullptr );

	// 4. 背景の輪郭の線と丸まる筆
	graphics_manager_->set_default_render_target();
	stroke_renderer_->render( objects, color, normal_depth, stroke::StrokeRenderer::LINE, ObjectLayer::BACKGROUND );

	// 5. 背景でない物（アイテム・敵など）は、背景に埋もれないよう、不透明の筆でくっきり描く
	stroke_renderer_->render( objects, color, normal_depth, stroke::StrokeRenderer::ALL, ObjectLayer::FOREGROUND, true );
}

void StyleLab::render_strokes( StyleObjects& objects )
{
	auto* color = color_texture_->resolve_for_sampling();
	auto* normal_depth = normal_depth_texture_->resolve_for_sampling();

	stroke_renderer_->update();

	auto* previous_shader = graphics_manager_->get_post_effect_shader();

	// 下塗りの値（筆の幅など）は post_effect_style と同じ名前で持つので、調整の窓の値を写す
	auto* style_shader = get_style_shader();
	auto* under_shader = graphics_manager_->get_shader( "post_effect_stroke_under" );

	for ( const auto& parameter : * style_shader->get_parameter_info_list() )
	{
		under_shader->set_float( parameter.name.c_str(), style_shader->get_float( parameter.name.c_str() ) );
	}

	// 筆どうしの前後だけを深度で決めるので、元の絵の深度は消す（元の絵の前後は、法線と深度のテクスチャと比べる）
	graphics_manager_->clear_default_view();

	if ( stroke_renderer_->get_data().medium > 0.5f )
	{
		render_watercolor_strokes( objects, color, normal_depth, foreground_texture_ ? foreground_texture_->resolve_for_sampling() : nullptr, under_shader );
		graphics_manager_->set_post_effect_shader( previous_shader );
		graphics_manager_->set_input_layout( "main" );
		return;
	}

	under_shader->set_texture_at( 1, normal_depth );
	under_shader->set_texture_at( 2, brush_tile_texture_.get() );
	graphics_manager_->set_post_effect_shader( under_shader );
	graphics_manager_->render_post_effect( color_texture_.get() );
	graphics_manager_->set_post_effect_shader( previous_shader );
	under_shader->set_texture_at( 1, nullptr );
	under_shader->set_texture_at( 2, nullptr );

	graphics_manager_->set_default_render_target();
	stroke_renderer_->render( objects, color, normal_depth );

	graphics_manager_->set_input_layout( "main" );
}

void StyleLab::render_gui()
{
	if ( ! is_gui_visible_ )
	{
		return;
	}

	ImGui::SetNextWindowSize( ImVec2( 860.f, 900.f ), ImGuiCond_FirstUseEver );
	ImGui::Begin( "手描き風の表現（F6 : 切り替え・F7 : この窓）###style_lab" );
	ImGui::PushItemWidth( 360.f );

	int mode = static_cast< int >( mode_ );

	ImGui::RadioButton( "なし", & mode, -1 ); ImGui::SameLine();
	ImGui::RadioButton( "鉛筆", & mode, 0 ); ImGui::SameLine();
	ImGui::RadioButton( "インク", & mode, 1 ); ImGui::SameLine();
	ImGui::RadioButton( "水彩", & mode, 2 );
	ImGui::Text( "テクスチャの細部を残す :" ); ImGui::SameLine();
	ImGui::RadioButton( "鉛筆##detail", & mode, 3 ); ImGui::SameLine();
	ImGui::RadioButton( "インク##detail", & mode, 4 ); ImGui::SameLine();
	ImGui::RadioButton( "水彩##detail", & mode, 5 );
	ImGui::RadioButton( "筆で塗る", & mode, 6 ); ImGui::SameLine();
	ImGui::RadioButton( "描き込みの濃淡", & mode, 7 ); ImGui::SameLine();
	ImGui::RadioButton( "筆を 1 本ずつ", & mode, 8 ); ImGui::SameLine();
	ImGui::RadioButton( "筆を 1 本ずつ＋手の遅れ", & mode, 9 );

	if ( mode != static_cast< int >( mode_ ) )
	{
		set_mode( static_cast< Mode >( mode ) );
	}

	if ( is_stroke_mode() )
	{
		auto& d = stroke_renderer_->get_data();

		ImGui::SliderFloat( "筆の幅（画素）", & d.width, 5.f, 40.f );
		ImGui::SliderFloat( "手の遅れ", & d.lag, 0.f, 3.f );
		ImGui::SliderFloat( "遅れの上限（画素）", & d.max_shift, 5.f, 200.f );
		ImGui::SliderFloat( "描き直しのずれ（画素）", & d.boil, 0.f, 8.f );
		ImGui::SliderFloat( "1 秒に描き直す回数", & d.boil_rate, 0.f, 24.f );
		ImGui::SliderFloat( "輪郭の線の太さ（画素）", & d.line_width, 0.f, 8.f );
		ImGui::SliderFloat( "輪郭の線の濃さ", & d.line_darkness, 0.f, 1.f );
		ImGui::SliderFloat( "輪郭の線の走りすぎ（割合）", & d.overshoot, 0.f, 1.f );
		ImGui::SliderFloat( "面を塗る筆の走りすぎ", & d.fill_overshoot, 0.f, 1.f );
		{
			bool is_watercolor = d.medium > 0.5f;

			if ( ImGui::Checkbox( "水彩（半透明に重ね、にじませる）", & is_watercolor ) ) { d.medium = is_watercolor ? 1.f : 0.f; }
		}

		if ( d.medium > 0.5f )
		{
			ImGui::SliderFloat( "水彩 : 筆 1 本の濃さ", & d.watercolor_opacity, 0.05f, 1.f );
			ImGui::SliderFloat( "水彩 : にじみ", & d.watercolor_bleed, 0.f, 1.f );
			ImGui::SliderFloat( "水彩 : 下塗りの濃さ", & d.watercolor_wash, 0.f, 1.f );
			ImGui::SliderFloat( "水彩 : 面を塗る筆の割合", & d.watercolor_fill_ratio, 0.f, 1.f );
			ImGui::SliderFloat( "水彩 : 置いてから乾くまで（秒）", & d.bleed_duration, 0.1f, 5.f );
			ImGui::SliderFloat( "水彩 : 場所ごとに置き足す周期（秒）", & d.bleed_period, 0.5f, 10.f );
			ImGui::SliderFloat( "水彩 : 絵の具が流れる速さ", & d.flow_speed, 0.f, 4.f );
			ImGui::Text( "前の拍からの乾き具合 : %.2f", d.dryness );
			ImGui::SliderFloat( "水彩 : にじみで色が混ざる強さ", & d.watercolor_flow, 0.f, 1.f );
			ImGui::SliderFloat( "水彩 : にじみの先に絵の具がたまる強さ", & d.watercolor_pool, 0.f, 1.f );
			ImGui::SliderFloat( "水彩 : 細かい書き込み", & d.watercolor_detail, 0.f, 2.f );
		}

		ImGui::SliderFloat( "曲の拍に反応する強さ", & d.beat_strength, 0.f, 3.f );
		ImGui::Text( "今の音の強さ : %.2f・拍の進み具合 : %.2f・拍の数 : %.0f（ステージの倍率が 0 なら反応しない）", graphics_manager_->get_frame_drawing_render_data()->data().accent, graphics_manager_->get_frame_render_data()->data().beat_progress, d.beat_count );
		ImGui::SliderFloat( "走りすぎの弧の大きさ（画素）", & d.overshoot_size, 5.f, 80.f );
		ImGui::SliderFloat( "かすれ", & d.dry, 0.f, 1.f );
		ImGui::SliderFloat( "筆ごとの色のむら", & d.color_jitter, 0.f, 1.f );
		ImGui::SliderFloat( "彩度", & d.vividness, 0.f, 2.f );
		ImGui::SliderFloat( "草として立てる割合", & d.grass, 0.f, 1.f );
		ImGui::Separator();
		ImGui::Text( "下塗り（空・地面・筆の隙間）" );
	}

	if ( auto* shader = get_style_shader() )
	{
		// シェーダーの共通の窓（Shader::render_parameter_gui）は、名前が英語で、別の窓がこの窓に重なるので使わない
		for ( const auto& label : PARAMETER_LABELS )
		{
			if ( is_stroke_mode() && ! label.is_used_by_stroke )
			{
				continue;
			}

			for ( const auto& info : * shader->get_parameter_info_list() )
			{
				float_t value = shader->get_float( label.name );

				if ( info.name == label.name && ImGui::SliderFloat( label.label, & value, info.min, info.max ) )
				{
					shader->set_float( label.name, value );
				}
			}
		}
	}

	ImGui::PopItemWidth();
	ImGui::End();
}

} // namespace blue_sky::graphics
