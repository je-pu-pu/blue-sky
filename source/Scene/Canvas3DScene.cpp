#include "Canvas3DScene.h"

#include <blue_sky/DebugLog.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/graphics/TextStyle.h>
#include <core/graphics/VertexBuffer.h>

#include <game/MainLoop.h>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace blue_sky
{

namespace
{

/// 当時 Tab キーで切り替えたモデル（並びも同じ）
constexpr std::array< const char_t*, 8 > MODEL_NAMES =
{
	"boxes",
	"blue-sky-box3",
	"blue-sky-building-3",
	"blue-sky-building-11",
	"blue-sky-building-12",
	"grid-building",
	"grid",
	"grid-cube",
};

constexpr int DEFAULT_MODEL_INDEX = 4;

/// 当時の画面の縦の画素数
constexpr float_t CANVAS_HEIGHT = 480.f;

} // namespace

Canvas3DScene::Canvas3DScene( GameMain& game_main )
	: Scene( game_main )
	, constant_buffer_( std::make_unique< ConstantBufferTyped< ConstantBufferData, core::graphics::shader_slot::constant_buffer::BRUSH > >( get_graphics_manager()->create_constant_buffer( sizeof( ConstantBufferData ), core::graphics::shader_slot::constant_buffer::BRUSH ) ) )
{
	string_t model_name = get_stage_name();

	const auto take = [&] ( const char_t* suffix )
	{
		const auto n = model_name.find( suffix );

		if ( n != string_t::npos )
		{
			model_name.erase( n, string_t( suffix ).size() );
		}

		return n != string_t::npos;
	};

	set_run_away( take( ":run1" ) ? 1 : ( take( ":run2" ) ? 2 : 0 ) );
	options_.is_circle = take( ":circle" );

	const auto i = std::find( MODEL_NAMES.begin(), MODEL_NAMES.end(), model_name );
	load_model( i != MODEL_NAMES.end() ? static_cast< int >( i - MODEL_NAMES.begin() ) : DEFAULT_MODEL_INDEX );
}

Canvas3DScene::~Canvas3DScene()
{
	if ( walk_count_ > 0 )
	{
		debug_log( "[Canvas3D] 筆を歩かせた時間の平均 : " + std::to_string( walk_total_ / walk_count_ ) + " ミリ秒（" + std::to_string( walk_count_ ) + " 回）" );
	}
}

void Canvas3DScene::load_model( int index )
{
	model_index_ = index;

	const string_t file_name = string_t( "media/canvas_3d/" ) + MODEL_NAMES[ index ] + ".obj";
	std::ifstream in( file_name );

	if ( ! in )
	{
		debug_log( "[Canvas3D] モデルを読めません : " + file_name );
	}

	model_ = graphics::stroke::HumanTouchModel::load( in );
	canvas_.reset();
	set_view( false );

	debug_log( "[Canvas3D] " + file_name + " : 頂点 " + std::to_string( model_.vertices.size() ) + "・面 " + std::to_string( model_.faces.size() ) + "・線 " + std::to_string( model_.lines.size() ) );
}

/**
 * 筆が終点を通り過ぎて走りすぎる設定にする（当時は Z〜N のキーで変えられた値）
 */
void Canvas3DScene::set_run_away( int level )
{
	const graphics::stroke::HumanTouchOptions original;

	run_away_level_ = level;
	options_.direction_offset = level == 0 ? original.direction_offset : ( level == 1 ? 0.1f : 0.25f );
	options_.direction_fix = level == 0 ? original.direction_fix : ( level == 1 ? 0.012f : 0.002f );
	options_.direction_fix_plus = level == 0 ? original.direction_fix_plus : ( level == 1 ? 0.0004f : 0.00005f );
}

/**
 * 視点を、当時の起動したときの場所（原点）か、モデルの全体が入る場所に置く
 */
void Canvas3DScene::set_view( bool is_original )
{
	const graphics::stroke::HumanTouchOptions original;

	options_.eye[ 0 ] = options_.eye[ 1 ] = options_.eye[ 2 ] = 0.f;
	options_.eye_far = original.eye_far;

	if ( is_original || model_.vertices.empty() )
	{
		return;
	}

	// 縦の軸で回しても収まるように、軸からの距離で大きさを測る
	float_t top = 1e10f, bottom = -1e10f, radius = 0.f;

	for ( const auto& v : model_.vertices )
	{
		top = std::min( top, v[ 1 ] * 0.25f );
		bottom = std::max( bottom, v[ 1 ] * 0.25f );
		radius = std::max( radius, std::hypot( v[ 0 ], v[ 2 ] ) * 0.25f );
	}

	// 手前の端（奥行き -radius）の遠近の割合の 4 乗 × 大きさ が、画面に収まる所まで下がる（小さなモデルなら近づく）
	options_.eye_far = std::max( original.eye_far, radius * 3.f );
	options_.eye[ 1 ] = ( top + bottom ) * 0.5f;

	const float_t size = std::max( ( bottom - top ) * 0.5f, radius * 0.6f );
	const float_t s = std::pow( 1.1f / std::max( size, 0.01f ), 0.25f );

	options_.eye[ 2 ] = std::clamp( options_.eye_far * ( s - 1.f ) - radius * 0.3f, -options_.eye_far, options_.eye_far * 0.25f );
}

void Canvas3DScene::rotate( int axis, float_t degree )
{
	if ( degree == 0.f )
	{
		return;
	}

	const float_t a = degree * 3.14159265f / 180.f;
	const float_t s = std::sin( a ), c = std::cos( a );

	for ( auto& v : model_.vertices )
	{
		const auto p = v;

		switch ( axis )
		{
			case 0: v = { p[ 0 ], p[ 1 ] * c - p[ 2 ] * s, p[ 1 ] * s + p[ 2 ] * c }; break;
			case 1: v = { p[ 0 ] * c + p[ 2 ] * s, p[ 1 ], -p[ 0 ] * s + p[ 2 ] * c }; break;
			case 2: v = { p[ 0 ] * c - p[ 1 ] * s, p[ 0 ] * s + p[ 1 ] * c, p[ 2 ] }; break;
		}
	}
}

/**
 * 当時と同じキーの操作（1 回の描き直しごとに呼ぶ）
 */
void Canvas3DScene::update_keys()
{
	if ( ImGui::GetIO().WantTextInput )
	{
		return;
	}

	const auto axis = [] ( ImGuiKey minus, ImGuiKey plus ) -> float_t
	{
		return ( ImGui::IsKeyDown( plus ) ? 1.f : 0.f ) - ( ImGui::IsKeyDown( minus ) ? 1.f : 0.f );
	};

	options_.eye[ 0 ] += axis( ImGuiKey_LeftArrow, ImGuiKey_RightArrow ) * 0.02f;
	options_.eye[ 1 ] += axis( ImGuiKey_UpArrow, ImGuiKey_DownArrow ) * 0.02f;
	options_.eye[ 2 ] += axis( ImGuiKey_Keypad9, ImGuiKey_Keypad3 ) * 0.05f;
	options_.eye_far = std::max( 1.f, options_.eye_far + axis( ImGuiKey_PageUp, ImGuiKey_PageDown ) * 0.1f );

	options_.direction_fix = std::max( 0.f, options_.direction_fix + axis( ImGuiKey_Z, ImGuiKey_X ) * 0.0001f );
	options_.direction_fix_plus = std::max( 0.f, options_.direction_fix_plus + axis( ImGuiKey_C, ImGuiKey_V ) * 0.00001f );
	options_.direction_offset += axis( ImGuiKey_B, ImGuiKey_N ) * 0.001f;

	rotate( 0, axis( ImGuiKey_Keypad8, ImGuiKey_Keypad2 ) );
	rotate( 1, axis( ImGuiKey_Keypad6, ImGuiKey_Keypad4 ) );

	if ( ImGui::IsKeyDown( ImGuiKey_Space ) )
	{
		rotate( 1, 1.f );
		rotate( 2, 0.1f );
	}
}

void Canvas3DScene::update()
{
	Scene::update();

	if ( ! ImGui::GetIO().WantTextInput )
	{
		if ( ImGui::IsKeyPressed( ImGuiKey_Tab, false ) ) { load_model( ( model_index_ + 1 ) % static_cast< int >( MODEL_NAMES.size() ) ); }
		if ( ImGui::IsKeyPressed( ImGuiKey_F, false ) ) { options_.is_face_visible = ! options_.is_face_visible; }
		if ( ImGui::IsKeyPressed( ImGuiKey_R, false ) ) { set_run_away( ( run_away_level_ + 1 ) % 3 ); }
		if ( ImGui::IsKeyPressed( ImGuiKey_Enter, false ) ) { set_view( true ); }
	}

	if ( is_window_visible_ )
	{
		render_window();
	}

	wait_ -= get_elapsed_time();

	// 60 回より速い画面でも、描き直す回数は変えない（端数で 1 コマ抜けないように、少し早めてよい）
	if ( wait_ > 0.001f )
	{
		return;
	}

	wait_ = std::max( wait_ + 1.f / draw_rate_, 0.f );

	update_keys();
	rotate( 1, auto_rotation_ );

	// 大きさは当時の縦 480 画素で数え、描くときに画面の大きさへ伸ばす
	canvas_.set_size( CANVAS_HEIGHT * get_width() / std::max( get_height(), 1 ), CANVAS_HEIGHT );

	const auto begin = std::chrono::steady_clock::now();
	canvas_.draw( model_, options_ );
	const float_t milliseconds = std::chrono::duration< float_t, std::milli >( std::chrono::steady_clock::now() - begin ).count();

	walk_milliseconds_ += ( milliseconds - walk_milliseconds_ ) * ( walk_count_ == 0 ? 1.f : 0.05f );
	walk_total_ += milliseconds;
	++walk_count_;

	const auto& segments = canvas_.get_segments();

	if ( ! vertex_buffer_ || segments.size() > vertex_buffer_size_ )
	{
		vertex_buffer_size_ = std::max< std::size_t >( segments.size() * 2, 20000 );
		vertex_buffer_ = get_graphics_manager()->create_dynamic_vertex_buffer( sizeof( graphics::stroke::HumanTouchSegment ), vertex_buffer_size_ );
	}

	vertex_buffer_->update( segments.data(), segments.size() );
}

void Canvas3DScene::render()
{
	auto* graphics_manager = get_graphics_manager();

	graphics_manager->setup_rendering();
	graphics_manager->clear_default_view( Color::from_256( 63, 63, 127 ) );

	if ( vertex_buffer_ )
	{
		ConstantBufferData data;
		data.screen_width = static_cast< float_t >( get_width() );
		data.screen_height = static_cast< float_t >( get_height() );
		data.scale = data.screen_height / CANVAS_HEIGHT;

		constant_buffer_->update( & data );

		graphics_manager->set_input_layout( "human_touch" );
		graphics_manager->set_primitive_topology( core::graphics::PrimitiveTopology::POINT_LIST );

		render_technique( "|human_touch", [&]
		{
			constant_buffer_->bind_to_all();
			vertex_buffer_->draw( canvas_.get_segments().size() );
		} );
	}

	const auto& statistics = canvas_.get_statistics();

	std::stringstream ss;
	ss << std::fixed << std::setprecision( 2 );
	ss << "FPS : " << get_main_loop()->get_last_fps() << ", 筆 : " << statistics.strokes << ", 円 : " << statistics.circles << " → 帯 : " << canvas_.get_segments().size()
		<< ", 筆の計算 : " << walk_milliseconds_ << " ミリ秒, " << MODEL_NAMES[ model_index_ ] << "\n";
	ss << "Tab : モデル / R : 筆の走りすぎ / F : 面 / 矢印・PageUp・PageDown : 視点 / Enter : 当時の視点 / Space : 回す / F7 : 調整の窓";

	core::graphics::TextStyle style;
	style.font_size = get_height() * 0.018f;
	style.outline_color = Color( 0.1f, 0.1f, 0.2f, 1.f );
	style.outline_width = 2.f;

	graphics_manager->draw_text( 10.f, 10.f, get_width() - 10.f, get_height() - 10.f, ss.str().c_str(), style );
}

void Canvas3DScene::render_window()
{
	ImGui::Begin( "canvas-3d（F7 : この窓）", & is_window_visible_ );

	if ( ImGui::BeginCombo( "モデル（Tab）", MODEL_NAMES[ model_index_ ] ) )
	{
		for ( int n = 0; n < static_cast< int >( MODEL_NAMES.size() ); ++n )
		{
			if ( ImGui::Selectable( MODEL_NAMES[ n ], n == model_index_ ) ) { load_model( n ); }
		}

		ImGui::EndCombo();
	}

	int level = run_away_level_;
	ImGui::Text( "筆の走りすぎ（R）" );
	if ( ImGui::RadioButton( "2012 年の値", & level, 0 ) ) { set_run_away( level ); } ImGui::SameLine();
	if ( ImGui::RadioButton( "少し", & level, 1 ) ) { set_run_away( level ); } ImGui::SameLine();
	if ( ImGui::RadioButton( "大きく", & level, 2 ) ) { set_run_away( level ); }

	if ( ImGui::Button( "全部 2012 年の値に戻す" ) ) { options_ = { }; run_away_level_ = 0; }
	ImGui::SameLine();
	ImGui::Checkbox( "円で描く（当時の描き方。遅い）", & options_.is_circle );

	ImGui::SliderFloat( "置くときの向きのずれ", & options_.direction_offset, -1.5f, 1.5f );
	ImGui::SliderFloat( "向きを直す強さ", & options_.direction_fix, 0.f, 0.05f, "%.5f", ImGuiSliderFlags_Logarithmic );
	ImGui::SliderFloat( "直す強さの増え方", & options_.direction_fix_plus, 0.f, 0.002f, "%.6f", ImGuiSliderFlags_Logarithmic );

	ImGui::Separator();
	ImGui::Checkbox( "面（F）", & options_.is_face_visible ); ImGui::SameLine(); ImGui::Checkbox( "線", & options_.is_line_visible );
	ImGui::SliderFloat( "面を奥へずらす", & options_.face_offset, 0.f, 0.001f, "%.5f" );
	ImGui::SliderFloat( "面の筆の太さ", & options_.face_width, 2.f, 40.f );
	ImGui::SliderFloat( "面の筆の太り方", & options_.face_width_plus, 0.f, 0.5f );
	ImGui::SliderFloat( "線の太さ", & options_.line_width, 1.f, 20.f );
	ImGui::SliderFloat( "線の太り方", & options_.line_width_plus, -0.1f, 0.5f );
	ImGui::SliderFloat( "太さの上限", & options_.width_max, 1.f, 100.f );

	ImGui::Separator();
	ImGui::SliderFloat( "頂点の揺れ", & options_.vertex_shake, 0.f, 40.f );
	ImGui::SliderFloat( "頂点が追いつく速さ", & options_.vertex_follow, 0.02f, 1.f );
	ImGui::SliderFloat( "1 秒に描き直す回数", & draw_rate_, 4.f, 120.f );
	ImGui::SliderFloat( "自動で回す角度", & auto_rotation_, -3.f, 3.f );
	ImGui::SliderFloat3( "視点", options_.eye, -5.f, 5.f );
	ImGui::SliderFloat( "遠近", & options_.eye_far, 2.f, 40.f );

	ImGui::End();
}

void Canvas3DScene::on_function_key_down( int key )
{
	if ( key == 7 )
	{
		is_window_visible_ = ! is_window_visible_;
	}
}

} // namespace blue_sky
