#include "ChaseHudSystem.h"

#include <Scene/BinocularView.h>
#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/ecs/chase/Throwing.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>
#include <blue_sky/ecs/component/chase/BalanceComponent.h>

#include <imgui.h>
#include <optional>
#include <sstream>

namespace blue_sky::ecs
{

using core::math::Vector;

void ChaseHudSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;

	draws_over_.clear();
	draws_over_.reserve( 16 );    // 描くときに指すので、場所を動かさない

	if ( game.run.is_replaying )
	{
		draw_replay( game );
		draw_run_end( game );
		return;
	}

	draw_wind( game );
	draw_hiding_view( game );
	binocular_view::draw( player.tool.binoculars );
	draw_tool_panel( game );

	core::graphics::TextStyle style;
	style.text_color = core::Color::White;
	style.font_size = 32.f;
	draw_over( [this, style, text = get_text( game )] { graphics_manager_->draw_text( 190.f, 16.f, 1900.f, 120.f, text.c_str(), style ); } );

	style.font_size = 20.f;
	draw_over( [this, style] { graphics_manager_->draw_text( 20.f, 1036.f, 1900.f, 1070.f,
		"WASD : 歩く　左 Shift : 走る（足音が響く）　Space : 跳ぶ　左 Ctrl : しゃがむ／立つ　Q・E : 覗く　　ホイール（1〜7 キー） : 道具を選ぶ　左クリック : 道具を使う　右クリック : 物に働きかける", style ); } );

	draw_run_end( game );
	draw_damage( game );
	if ( player.fps.umbrella_open ) { draw_umbrella(); }
}

void ChaseHudSystem::draw_hiding_view( chase::Game& game ) const
{
	auto& player = game.player;

	if ( player.hiding.shutter <= 0.f ) { return; }

	// 入る・出る途中で、内側の形（HideoutViewSystem）と入れ替わる瞬間だけ、暗くする
	const float dark = 1.f - std::abs( player.hiding.shutter * 2.f - 1.f );
	ImGui::GetForegroundDrawList()->AddRectFilled( ImVec2( 0.f, 0.f ), ImGui::GetIO().DisplaySize, IM_COL32( 5, 6, 10, static_cast< int >( 235.f * dark ) ) );
}

void ChaseHudSystem::draw_tool_panel( chase::Game& game )
{
	auto& player = game.player;

	const float unit = ImGui::GetIO().DisplaySize.y / 1080.f;
	const float right = ImGui::GetIO().DisplaySize.x;
	auto* draw = ImGui::GetForegroundDrawList();

	// 道具の絵。center を中心に、半分の大きさ r で描く
	auto icon = [&] ( ChaseItem item, const ImVec2& c, float r, int alpha )
	{
		auto at = [&] ( float x, float y ) { return ImVec2( c.x + x * r, c.y + y * r ); };
		switch ( item )
		{
		case ChaseItem::Firework:
			for ( int i = 0; i < 12; ++i )
			{
				const float a = i * 0.5236f, l = i % 2 ? 0.65f : 0.95f;
				draw->AddLine( at( std::cos( a ) * 0.25f, std::sin( a ) * 0.25f ), at( std::cos( a ) * l, std::sin( a ) * l ), i % 2 ? IM_COL32( 255, 220, 80, alpha ) : IM_COL32( 255, 110, 60, alpha ), r * 0.11f );
			}
			draw->AddCircleFilled( c, r * 0.18f, IM_COL32( 255, 255, 220, alpha ) );
			break;
		case ChaseItem::Smoke:
			draw->AddCircleFilled( at( -0.4f, 0.2f ),  r * 0.42f, IM_COL32( 150, 155, 165, alpha ) );
			draw->AddCircleFilled( at( 0.42f, 0.22f ), r * 0.40f, IM_COL32( 165, 170, 180, alpha ) );
			draw->AddCircleFilled( at( 0.02f, -0.2f ), r * 0.52f, IM_COL32( 205, 210, 220, alpha ) );
			break;
		case ChaseItem::Umbrella:
			draw->PathArcTo( at( 0.f, 0.05f ), r * 0.85f, 3.1416f, 6.2832f, 24 );
			draw->PathFillConvex( IM_COL32( 210, 50, 50, alpha ) );
			draw->AddLine( at( 0.f, -0.9f ), at( 0.f, 0.75f ), IM_COL32( 235, 225, 200, alpha ), r * 0.08f );
			draw->AddLine( at( 0.f, 0.75f ), at( 0.22f, 0.75f ), IM_COL32( 235, 225, 200, alpha ), r * 0.08f );
			break;
		case ChaseItem::Binoculars:
			for ( const float side : { -1.f, 1.f } )
			{
				const ImVec2 tube[] = { at( side * 0.22f - 0.17f, -0.65f ), at( side * 0.22f + 0.17f, -0.65f ), at( side * 0.46f + 0.36f, 0.35f ), at( side * 0.46f - 0.36f, 0.35f ) };
				draw->AddConvexPolyFilled( tube, 4, IM_COL32( 70, 78, 92, alpha ) );
				draw->AddCircleFilled( at( side * 0.46f, 0.42f ), r * 0.40f, IM_COL32( 45, 50, 60, alpha ) );
				draw->AddCircleFilled( at( side * 0.46f, 0.42f ), r * 0.28f, IM_COL32( 120, 190, 235, alpha ) );
			}
			draw->AddRectFilled( at( -0.14f, -0.35f ), at( 0.14f, 0.f ), IM_COL32( 95, 104, 120, alpha ) );
			break;
		case ChaseItem::Can:
		{
			const ImVec2 body[] = { at( -0.75f, 0.05f ), at( 0.35f, -0.62f ), at( 0.75f, 0.02f ), at( -0.35f, 0.70f ) };
			draw->AddConvexPolyFilled( body, 4, IM_COL32( 225, 70, 45, alpha ) );
			const ImVec2 stripe[] = { at( -0.38f, -0.18f ), at( -0.12f, -0.33f ), at( 0.28f, 0.31f ), at( 0.02f, 0.47f ) };
			draw->AddConvexPolyFilled( stripe, 4, IM_COL32( 245, 235, 210, alpha ) );
			draw->AddEllipseFilled( at( 0.55f, -0.30f ), ImVec2( r * 0.20f, r * 0.38f ), IM_COL32( 190, 195, 205, alpha ), -0.56f );
			draw->AddEllipse( at( 0.55f, -0.30f ), ImVec2( r * 0.13f, r * 0.27f ), IM_COL32( 110, 115, 125, alpha ), -0.56f, 0, r * 0.05f );
			break;
		}
		case ChaseItem::Slingshot:
		{
			const ImU32 wood = IM_COL32( 190, 125, 70, alpha ), rubber = IM_COL32( 225, 205, 160, alpha );
			draw->AddLine( at( 0.f, 0.9f ), at( 0.f, 0.15f ), wood, r * 0.26f );
			for ( const float side : { -1.f, 1.f } )
			{
				draw->AddLine( at( 0.f, 0.2f ), at( side * 0.55f, -0.3f ), wood, r * 0.22f );
				draw->AddLine( at( side * 0.55f, -0.25f ), at( side * 0.55f, -0.85f ), wood, r * 0.22f );
				draw->AddLine( at( side * 0.55f, -0.75f ), at( 0.f, -0.3f ), rubber, r * 0.09f );
			}
			draw->AddCircleFilled( at( 0.f, -0.3f ), r * 0.17f, IM_COL32( 165, 165, 170, alpha ) );
			break;
		}
		default:
			draw->AddCircle( c, r * 0.5f, IM_COL32( 200, 200, 200, alpha ), 32, r * 0.08f );
			draw->AddLine( at( -0.35f, 0.35f ), at( 0.35f, -0.35f ), IM_COL32( 200, 200, 200, alpha ), r * 0.08f );
			break;
		}
	};

	// 選んでいる道具（大きい枠）と、その上に並ぶ全部の枠（番号の順）
	const ImVec2 box_min( right - 190.f * unit, 800.f * unit ), box_max( right - 30.f * unit, 960.f * unit );
	draw->AddRectFilled( box_min, box_max, IM_COL32( 0, 0, 0, 130 ), 10.f * unit );
	draw->AddRect( box_min, box_max, IM_COL32( 255, 255, 255, 230 ), 10.f * unit, 0, 3.f * unit );
	const bool is_empty = throwing::is_throwable( player.tool.selected ) && throwing::get_count( player.tool, player.tool.selected ) <= 0;
	icon( player.tool.selected, ImVec2( right - 110.f * unit, 880.f * unit ), ( 58.f - 200.f * ( std::max )( 0.f, player.tool.switch_timer ) ) * unit, is_empty ? 70 : 255 );

	for ( int i = 0; i < static_cast< int >( ChaseItem::Max ); ++i )
	{
		const bool is_selected = i == static_cast< int >( player.tool.selected );
		const ImVec2 c( right + ( 40.f - 50.f * static_cast< float >( ChaseItem::Max ) + i * 50.f - 25.f ) * unit, 765.f * unit );
		const float half = 22.f * unit;
		draw->AddRectFilled( ImVec2( c.x - half, c.y - half ), ImVec2( c.x + half, c.y + half ), IM_COL32( 0, 0, 0, 130 ), 5.f * unit );
		if ( is_selected ) { draw->AddRect( ImVec2( c.x - half, c.y - half ), ImVec2( c.x + half, c.y + half ), IM_COL32( 255, 255, 255, 255 ), 5.f * unit, 0, 2.f * unit ); }
		icon( static_cast< ChaseItem >( i ), c, 16.f * unit, is_selected ? 255 : 130 );
	}

	string_t name = "何も持たない";
	if ( player.tool.selected == ChaseItem::Firework )  { name = "ネズミ花火 残り " + std::to_string( player.tool.firework_count ); }
	if ( player.tool.selected == ChaseItem::Can )       { name = player.tool.held_can ? "空き缶" : "空き缶（持っていない）"; }
	if ( player.tool.selected == ChaseItem::Smoke )     { name = "煙玉"; }
	if ( player.tool.selected == ChaseItem::Slingshot ) { name = "パチンコ 石 " + std::to_string( player.tool.stone_count ); }
	if ( player.tool.selected == ChaseItem::Binoculars ) { name = player.tool.is_looking ? "双眼鏡 " + std::to_string( static_cast< int >( std::lround( player.tool.zoom ) ) ) + " 倍（ホイールで変える）" : "双眼鏡（遠くを見る）"; }
	if ( player.tool.selected == ChaseItem::Umbrella ) { name = "傘（落ちる間、押し続ける） 残り " + std::to_string( player.tool.umbrella_count ); }

	core::graphics::TextStyle style;
	style.text_color = core::Color::White;
	style.font_size = 26.f;
	const float width = graphics_manager_->measure_text_width( name.c_str(), style.font_size );
	draw_over( [this, width, name, style] { graphics_manager_->draw_text( 1890.f - width, 972.f, 1910.f, 1010.f, name.c_str(), style ); } );
}

string_t ChaseHudSystem::get_text( const chase::Game& game ) const
{
	auto& run = game.run;
	auto& player = game.player;

	std::stringstream ss;

	if ( run.escaped_timer > 0.f )     { ss << ( run.is_quiet_escape ? "気づかれずに盗み出した！" : "逃げ切った！" ) << " もう一度、別の道でも盗めます\n"; }
	else if ( run.gate_timer > 0.f )   { ss << "警報 : " << run.alarm_cause << "！　門が開くまで あと " << static_cast< int >( std::ceil( run.gate_timer ) ) << " 秒\n"; }
	else if ( run.has_item && run.is_alarm_raised ) { ss << "門が開いた！ 緑の柱の門（3 か所のどれでも）から外へ\n"; }
	else if ( run.has_item )           { ss << "盗んだ。まだ気づかれていない。見つからないように、緑の柱の門から外へ\n"; }
	else if ( run.is_alarm_raised )    { ss << game.stage.goal << "から、黄色い品物を盗め（仕掛けは切れた）\n"; }
	else                            { ss << game.stage.goal << "から、黄色い品物を盗め。赤い光と赤い床に触れると警報が鳴る\n"; }

	ss << "体力 " << static_cast< int >( player.health.hp ) << ( player.health.slow_timer > 0.f ? "（足が鈍っている）" : "" );
	if ( player.fps.fly_enabled ) { ss << "　燃料 " << static_cast< int >( player.fps.fly_fuel * 100.f ) << "%"; }

	return ss.str();
}

void ChaseHudSystem::draw_run_end( chase::Game& game )
{
	auto& run = game.run;

	const ImVec2 size = ImGui::GetIO().DisplaySize;
	auto fade = [&] ( float alpha ) { ImGui::GetForegroundDrawList()->AddRectFilled( ImVec2( 0.f, 0.f ), size, IM_COL32( 0, 0, 0, static_cast< int >( std::clamp( alpha, 0.f, 1.f ) * 255.f ) ) ); };

	if ( run.end == ChaseRunComponent::End::None )
	{
		if ( run.fade_in_timer > 0.f ) { fade( run.fade_in_timer / 0.3f ); }
		return;
	}

	auto text = [&] ( const string_t& s, float font_size, float top )
	{
		core::graphics::TextStyle style;
		style.text_color = core::Color::White;
		style.font_size = font_size;
		const float width = graphics_manager_->measure_text_width( s.c_str(), font_size );
		draw_over( [this, s, font_size, top, width, style] { graphics_manager_->draw_text( 960.f - width * 0.5f, top, 1910.f, top + font_size * 1.4f, s.c_str(), style ); } );
	};
	if ( ! run.is_replaying ) { text( run.end == ChaseRunComponent::End::Escaped ? "逃げ切った！" : run.end == ChaseRunComponent::End::Caught ? "捕まった" : "倒れた", 84.f, 400.f ); }
	else { fade( 1.f - ( ChaseRunComponent::replay_time - run.end_timer ) / 0.2f ); }

	fade( 1.f - run.end_timer / 0.25f );
}

void ChaseHudSystem::draw_wind( const chase::Game& game ) const
{
	const auto& player = game.player;
	const auto* balance = player.entity->get_component< BalanceComponent >();
	if ( ! balance || balance->gust_time < 0.f ) { return; }

	const ImVec2 size = ImGui::GetIO().DisplaySize;
	const float total = BalanceComponent::warn_time + BalanceComponent::blow_time;
	const float strength = std::clamp( balance->gust_time / 0.4f, 0.f, 1.f ) * std::clamp( ( total - balance->gust_time ) / 0.4f, 0.f, 1.f );
	const Vector right( std::cos( player.fps.yaw ), 0.f, - std::sin( player.fps.yaw ) );
	const float side = balance->wind.dot( right );    // 画面の右へ吹くなら正
	auto* draw = ImGui::GetBackgroundDrawList();
	for ( int i = 0; i < 26; ++i )
	{
		const float k = static_cast< float >( i );
		const float y = std::fmod( k * 0.6180f, 1.f ), depth = 0.5f + 0.5f * std::fmod( k * 0.37f, 1.f );
		const float x = std::fmod( k * 0.271f + balance->gust_time * ( 1.1f + depth ), 1.f ) * 1.4f - 0.2f;
		const float length = size.x * ( 0.05f + 0.10f * depth ) * ( 0.25f + std::abs( side ) );
		const float px = side >= 0.f ? x * size.x : ( 1.f - x ) * size.x, py = y * size.y + 6.f * std::sin( balance->gust_time * 9.f + k );
		draw->AddLine( ImVec2( px, py ), ImVec2( px - ( side >= 0.f ? length : - length ), py ), IM_COL32( 255, 255, 255, static_cast< int >( 105.f * strength * depth ) ), size.y / 1080.f * ( 1.5f + 2.f * depth ) );
	}
}

void ChaseHudSystem::draw_replay( const chase::Game& game ) const
{
	const auto& run = game.run;
	const auto& frame = graphics_manager_->get_frame_render_data()->data();
	const ImVec2 size = ImGui::GetIO().DisplaySize;
	const float unit = size.y / 1080.f;
	const float time = ChaseRunComponent::replay_time - run.end_timer;
	auto* draw = ImGui::GetForegroundDrawList();

	auto to_screen = [&] ( const Vector& p ) -> std::optional< ImVec2 >
	{
		const Vector clip = ( Vector( p.x(), p.y(), p.z(), 1.f ) * frame.view ) * frame.projection;
		if ( clip.w() < 0.05f ) { return std::nullopt; }
		return ImVec2( ( clip.x() / clip.w() * 0.5f + 0.5f ) * size.x, ( 0.5f - clip.y() / clip.w() * 0.5f ) * size.y );
	};

	if ( run.notice.eye )
	{
		// ロボットの目で見た画 : 赤い走査線と、自分の姿を捉える枠
		draw->AddRectFilled( ImVec2( 0.f, 0.f ), size, IM_COL32( 255, 40, 20, 38 ) );
		for ( float y = std::fmod( time * 60.f, 6.f ) * unit; y < size.y; y += 6.f * unit ) { draw->AddLine( ImVec2( 0.f, y ), ImVec2( size.x, y ), IM_COL32( 60, 0, 0, 60 ), 1.5f * unit ); }

		const auto feet = to_screen( run.notice.place ), head = to_screen( run.notice.place + Vector( 0.f, run.notice.is_crouched ? 1.0f : 1.75f, 0.f ) );
		if ( feet && head )
		{
			const float close = std::clamp( time / 0.5f, 0.f, 1.f );    // 広い枠が、縮んで捉える
			const float half_h = ( feet->y - head->y ) * 0.5f * ( 1.15f + 1.6f * ( 1.f - close ) * ( 1.f - close ) ), half_w = half_h * 0.6f;
			const ImVec2 c( ( feet->x + head->x ) * 0.5f, ( feet->y + head->y ) * 0.5f );
			const bool is_lit = close < 1.f || std::fmod( time, 0.3f ) < 0.2f;
			for ( const float sx : { -1.f, 1.f } )
			{
				for ( const float sy : { -1.f, 1.f } )
				{
					const ImVec2 corner( c.x + sx * half_w, c.y + sy * half_h );
					const ImU32 color = IM_COL32( 255, 70, 40, is_lit ? 255 : 110 );
					draw->AddLine( corner, ImVec2( corner.x - sx * half_w * 0.45f, corner.y ), color, 5.f * unit );
					draw->AddLine( corner, ImVec2( corner.x, corner.y - sy * half_w * 0.45f ), color, 5.f * unit );
				}
			}
		}
	}
	else
	{
		// 音・仕掛け : その場所から、床に沿って輪が広がる
		for ( int ring = 0; ring < 4; ++ring )
		{
			const float age = time - 0.35f * static_cast< float >( ring );
			if ( age <= 0.f ) { continue; }
			const float radius = 0.4f + age * 4.5f;
			const int alpha = static_cast< int >( 230.f * std::clamp( 1.f - age / 1.5f, 0.f, 1.f ) );
			std::vector< ImVec2 > points;
			for ( int i = 0; i <= 48; ++i )
			{
				const float a = 6.2831853f * static_cast< float >( i ) / 48.f;
				if ( const auto p = to_screen( run.notice.place + Vector( std::sin( a ) * radius, 0.05f, std::cos( a ) * radius ) ) ) { points.push_back( * p ); }
			}
			if ( points.size() > 2 && alpha > 0 ) { draw->AddPolyline( points.data(), static_cast< int >( points.size() ), IM_COL32( 255, 170, 40, alpha ), 0, 6.f * unit ); }
		}
	}

	// 上下の黒い帯 : いまの出来事ではなく、見せ直していると分かるように
	const float bar = size.y * 0.1f * std::clamp( time / 0.25f, 0.f, 1.f );
	draw->AddRectFilled( ImVec2( 0.f, 0.f ), ImVec2( size.x, bar ), IM_COL32( 0, 0, 0, 255 ) );
	draw->AddRectFilled( ImVec2( 0.f, size.y - bar ), size, IM_COL32( 0, 0, 0, 255 ) );
}

void ChaseHudSystem::draw_damage( const chase::Game& game ) const
{
	auto& player = game.player;

	float a = 0.f;
	if ( player.health.hit_flash > 0.f )  { a = ( std::max )( a, ( player.health.hit_flash / 0.35f ) * 0.35f ); }    // 弾が当たった
	if ( player.health.fall_flash > 0.f ) { a = ( std::max )( a, ( player.health.fall_flash / 0.5f ) * 0.45f ); }    // 高い所から落ちた
	if ( player.health.hp < 30.f )        { a = ( std::max )( a, ( 1.f - player.health.hp / 30.f ) * 0.22f ); }    // 体力が少ない
	if ( a <= 0.002f ) { return; }

	ImGui::GetForegroundDrawList()->AddRectFilled( ImVec2( 0.f, 0.f ), ImGui::GetIO().DisplaySize, IM_COL32( 200, 20, 20, static_cast< int >( ( std::min )( a, 1.f ) * 255.f ) ) );
}

void ChaseHudSystem::draw_umbrella() const
{
	// 傘オーバーレイ: 開いている間、画面上部から吊り下がる和傘の内側を描く。
	// 一人称では傘は視界の外（頭上）にあって見えないので、HUD 文字だけでは効果が分かりにくい。
	// 画面上部を覆う「傘の下から見上げた内側」を描いて、落下が緩んでいることを体で伝える。
	const ImVec2 sz = ImGui::GetIO().DisplaySize;
	auto*        dl = ImGui::GetForegroundDrawList();

	const float cx   = sz.x * 0.5f;
	const float hubY = sz.y * 0.02f;   // 中棒の先（頂点＝一番近い）
	const float half = sz.x * 0.52f;   // 画面幅より少し広く張り出す
	const float sag  = sz.y * 0.30f;   // 縁の垂れ下がり

	constexpr int K = 10;
	ImVec2 hem[ K + 1 ];
	for ( int i = 0; i <= K; ++i )
	{
		const float f  = static_cast< float >( i ) / K - 0.5f;  // -0.5..0.5
		const float y  = hubY + sag * ( 4.f * f * f );          // 放物線: 中央が高く縁が垂れる
		hem[ i ] = ImVec2( cx + f * 2.f * half, y );
	}

	const ImVec2 hub( cx, hubY );
	const ImU32  panel_a = IM_COL32( 198,  66,  52, 224 );  // 和傘の朱
	const ImU32  panel_b = IM_COL32( 226, 120,  96, 224 );  // 明るい朱（コマの交互）
	const ImU32  rib     = IM_COL32(  74,  26,  22, 235 );  // 骨・縁（濃い焦茶）

	// 扇形パネル（交互色）＝傘のコマ
	for ( int i = 0; i < K; ++i )
	{
		dl->AddTriangleFilled( hub, hem[ i ], hem[ i + 1 ], ( i & 1 ) ? panel_b : panel_a );
	}
	// スカラップ（縁の下向きの膨らみ）＝和傘のフチのなみなみ
	for ( int i = 0; i < K; ++i )
	{
		const ImVec2 mid( ( hem[ i ].x + hem[ i + 1 ].x ) * 0.5f,
		                  ( hem[ i ].y + hem[ i + 1 ].y ) * 0.5f + sz.y * 0.03f );
		dl->AddTriangleFilled( hem[ i ], hem[ i + 1 ], mid, ( i & 1 ) ? panel_a : panel_b );
	}
	// 骨（ハブ→縁の放射線）と縁のライン
	for ( int i = 0; i <= K; ++i )
	{
		dl->AddLine( hub, hem[ i ], rib, 2.f );
	}
	dl->AddPolyline( hem, K + 1, rib, 0, 2.5f );
	dl->AddCircleFilled( hub, 5.f, rib );  // 中棒の先端（石突）
}

void ChaseHudSystem::draw_over( std::function< void() > draw )
{
	// draw_text は imgui より先に描かれるので、そのままでは覆いの下に隠れる。imgui の描く順の中へ差し込む
	draws_over_.push_back( std::move( draw ) );
	auto* list = ImGui::GetForegroundDrawList();
	list->AddCallback( [] ( const ImDrawList*, const ImDrawCmd* command ) { ( * static_cast< std::function< void() >* >( command->UserCallbackData ) )(); }, & draws_over_.back() );
	list->AddCallback( ImDrawCallback_ResetRenderState, nullptr );
}

} // namespace blue_sky::ecs
