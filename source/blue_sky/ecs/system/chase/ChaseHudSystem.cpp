#include "ChaseHudSystem.h"

#include <Scene/BinocularView.h>
#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/ecs/chase/Replay.h>
#include <blue_sky/ecs/chase/Throwing.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>
#include <blue_sky/ecs/component/chase/BalanceComponent.h>
#include <blue_sky/ecs/component/chase/CoinComponent.h>
#include <blue_sky/ecs/component/chase/ThrowAimComponent.h>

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
	draw_focus_lines( game );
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
		auto tone = [&] ( int red, int green, int blue ) { return IM_COL32( red, green, blue, alpha ); };
		auto at = [&] ( float x, float y ) { return ImVec2( c.x + x * r, c.y + y * r ); };
		switch ( item )
		{
		case ChaseItem::Firework:
			for ( int i = 0; i < 12; ++i )
			{
				const float a = i * 0.5236f, l = i % 2 ? 0.65f : 0.95f;
				draw->AddLine( at( std::cos( a ) * 0.25f, std::sin( a ) * 0.25f ), at( std::cos( a ) * l, std::sin( a ) * l ), i % 2 ? tone( 255, 220, 80 ) : tone( 255, 110, 60 ), r * 0.11f );
			}
			draw->AddCircleFilled( c, r * 0.18f, tone( 255, 255, 220 ) );
			break;
		case ChaseItem::Smoke:
			draw->AddCircleFilled( at( -0.4f, 0.2f ),  r * 0.42f, tone( 150, 155, 165 ) );
			draw->AddCircleFilled( at( 0.42f, 0.22f ), r * 0.40f, tone( 165, 170, 180 ) );
			draw->AddCircleFilled( at( 0.02f, -0.2f ), r * 0.52f, tone( 205, 210, 220 ) );
			break;
		case ChaseItem::Umbrella:
			draw->PathArcTo( at( 0.f, 0.05f ), r * 0.85f, 3.1416f, 6.2832f, 24 );
			draw->PathFillConvex( tone( 210, 50, 50 ) );
			draw->AddLine( at( 0.f, -0.9f ), at( 0.f, 0.75f ), tone( 235, 225, 200 ), r * 0.08f );
			draw->AddLine( at( 0.f, 0.75f ), at( 0.22f, 0.75f ), tone( 235, 225, 200 ), r * 0.08f );
			break;
		case ChaseItem::Binoculars:
			for ( const float side : { -1.f, 1.f } )
			{
				const ImVec2 tube[] = { at( side * 0.22f - 0.17f, -0.65f ), at( side * 0.22f + 0.17f, -0.65f ), at( side * 0.46f + 0.36f, 0.35f ), at( side * 0.46f - 0.36f, 0.35f ) };
				draw->AddConvexPolyFilled( tube, 4, tone( 70, 78, 92 ) );
				draw->AddCircleFilled( at( side * 0.46f, 0.42f ), r * 0.40f, tone( 45, 50, 60 ) );
				draw->AddCircleFilled( at( side * 0.46f, 0.42f ), r * 0.28f, tone( 120, 190, 235 ) );
			}
			draw->AddRectFilled( at( -0.14f, -0.35f ), at( 0.14f, 0.f ), tone( 95, 104, 120 ) );
			break;
		case ChaseItem::Can:
		{
			const ImVec2 body[] = { at( -0.75f, 0.05f ), at( 0.35f, -0.62f ), at( 0.75f, 0.02f ), at( -0.35f, 0.70f ) };
			draw->AddConvexPolyFilled( body, 4, tone( 225, 70, 45 ) );
			const ImVec2 stripe[] = { at( -0.38f, -0.18f ), at( -0.12f, -0.33f ), at( 0.28f, 0.31f ), at( 0.02f, 0.47f ) };
			draw->AddConvexPolyFilled( stripe, 4, tone( 245, 235, 210 ) );
			draw->AddEllipseFilled( at( 0.55f, -0.30f ), ImVec2( r * 0.20f, r * 0.38f ), tone( 190, 195, 205 ), -0.56f );
			draw->AddEllipse( at( 0.55f, -0.30f ), ImVec2( r * 0.13f, r * 0.27f ), tone( 110, 115, 125 ), -0.56f, 0, r * 0.05f );
			break;
		}
		case ChaseItem::Slingshot:
		{
			const ImU32 wood = tone( 190, 125, 70 ), rubber = tone( 225, 205, 160 );
			draw->AddLine( at( 0.f, 0.9f ), at( 0.f, 0.15f ), wood, r * 0.26f );
			for ( const float side : { -1.f, 1.f } )
			{
				draw->AddLine( at( 0.f, 0.2f ), at( side * 0.55f, -0.3f ), wood, r * 0.22f );
				draw->AddLine( at( side * 0.55f, -0.25f ), at( side * 0.55f, -0.85f ), wood, r * 0.22f );
				draw->AddLine( at( side * 0.55f, -0.75f ), at( 0.f, -0.3f ), rubber, r * 0.09f );
			}
			draw->AddCircleFilled( at( 0.f, -0.3f ), r * 0.17f, tone( 165, 165, 170 ) );
			break;
		}
		default:
			draw->AddCircle( c, r * 0.5f, tone( 200, 200, 200 ), 32, r * 0.08f );
			draw->AddLine( at( -0.35f, 0.35f ), at( 0.35f, -0.35f ), tone( 200, 200, 200 ), r * 0.08f );
			break;
		}
	};

	// 選んでいる道具（大きい枠）と、その上に並ぶ全部の枠（番号の順）
	const ImVec2 box_min( right - 190.f * unit, 800.f * unit ), box_max( right - 30.f * unit, 960.f * unit );

	// 限りのある道具は、残りの数を粒で見せる。使った分は、空の粒になる
	struct Stock { int count, start; };
	auto get_stock = [&] ( ChaseItem item ) -> Stock
	{
		switch ( item )
		{
		case ChaseItem::Firework:  return { player.tool.firework_count, ToolComponent::firework_start };
		case ChaseItem::Smoke:     return { player.tool.smoke_count, ToolComponent::smoke_start };
		case ChaseItem::Umbrella:  return { player.tool.umbrella_count, ToolComponent::umbrella_start };
		case ChaseItem::Slingshot: return { player.tool.stone_count, ToolComponent::stone_max };
		case ChaseItem::Can:       return { player.tool.held_can ? 1 : 0, 1 };
		default:                   return { 0, 0 };
		}
	};
	auto draw_stock = [&] ( const Stock& stock, const ImVec2& center, float step, float radius )
	{
		for ( int i = 0; i < ( std::max )( stock.count, stock.start ); ++i )
		{
			const ImVec2 p( center.x + ( static_cast< float >( i ) - ( ( std::max )( stock.count, stock.start ) - 1 ) * 0.5f ) * step, center.y );
			if ( i < stock.count ) { draw->AddCircleFilled( p, radius, IM_COL32( 255, 220, 80, 255 ) ); }
			else { draw->AddCircle( p, radius, IM_COL32( 170, 170, 170, 200 ), 0, radius * 0.35f ); }
		}
	};
	const Stock selected_stock = get_stock( player.tool.selected );
	const bool is_empty = selected_stock.start > 0 && selected_stock.count <= 0;

	// 絵はいつも色付き（何の道具かが分かるように）。持っているかどうかは、地の色で分ける : 使える物は明るい青、持っていない物は暗い色。後ろの画面が透けて見える濃さにする
	constexpr ImU32 usable_back = IM_COL32( 60, 145, 225, 135 ), empty_back = IM_COL32( 8, 8, 12, 120 );
	constexpr int icon_alpha = 215;
	draw->AddRectFilled( box_min, box_max, is_empty ? empty_back : usable_back, 10.f * unit );
	draw->AddRect( box_min, box_max, IM_COL32( 255, 255, 255, 190 ), 10.f * unit, 0, 3.f * unit );
	const ImVec2 selected_center( right - 110.f * unit, 872.f * unit );
	icon( player.tool.selected, selected_center, ( 54.f - 200.f * ( std::max )( 0.f, player.tool.switch_timer ) ) * unit, icon_alpha );
	draw_stock( selected_stock, ImVec2( right - 110.f * unit, 945.f * unit ), selected_stock.start > 3 ? 16.f * unit : 24.f * unit, selected_stock.start > 3 ? 5.f * unit : 7.f * unit );

	for ( int i = 0; i < static_cast< int >( ChaseItem::Max ); ++i )
	{
		const bool is_selected = i == static_cast< int >( player.tool.selected );
		const ImVec2 c( right + ( 40.f - 50.f * static_cast< float >( ChaseItem::Max ) + i * 50.f - 25.f ) * unit, 765.f * unit );
		const float half = 22.f * unit;
		const Stock stock = get_stock( static_cast< ChaseItem >( i ) );
		const bool is_used_up = stock.start > 0 && stock.count <= 0;
		draw->AddRectFilled( ImVec2( c.x - half, c.y - half ), ImVec2( c.x + half, c.y + half ), is_used_up ? empty_back : usable_back, 5.f * unit );
		if ( is_selected ) { draw->AddRect( ImVec2( c.x - half, c.y - half ), ImVec2( c.x + half, c.y + half ), IM_COL32( 255, 255, 255, 255 ), 5.f * unit, 0, 2.f * unit ); }
		icon( static_cast< ChaseItem >( i ), c, 17.f * unit, icon_alpha );
		if ( stock.count > 0 )
		{
			// 残りの数
			const string_t count = std::to_string( stock.count );
			const float size = 19.f * unit;
			const ImVec2 at( c.x + half - size * 0.62f, c.y + half - size * 0.95f );
			for ( const float x : { -1.f, 1.f } ) { for ( const float y : { -1.f, 1.f } ) { draw->AddText( ImGui::GetFont(), size, ImVec2( at.x + x * 1.5f * unit, at.y + y * 1.5f * unit ), IM_COL32( 0, 0, 0, 255 ), count.c_str() ); } }
			draw->AddText( ImGui::GetFont(), size, at, IM_COL32( 255, 225, 90, 255 ), count.c_str() );
		}
	}

	string_t name = "何も持たない";
	if ( player.tool.selected == ChaseItem::Firework )  { name = is_empty ? "ネズミ花火 なし" : "ネズミ花火 残り " + std::to_string( player.tool.firework_count ); }
	if ( player.tool.selected == ChaseItem::Can )       { name = player.tool.held_can ? "空き缶" : "空き缶 なし"; }
	if ( player.tool.selected == ChaseItem::Smoke )     { name = is_empty ? "煙玉 なし" : "煙玉 残り " + std::to_string( player.tool.smoke_count ); }
	if ( player.tool.selected == ChaseItem::Slingshot ) { name = is_empty ? "パチンコ 石なし" : "パチンコ 石 " + std::to_string( player.tool.stone_count ); }
	if ( player.tool.selected == ChaseItem::Binoculars ) { name = player.tool.is_looking ? "双眼鏡 " + std::to_string( static_cast< int >( std::lround( player.tool.zoom ) ) ) + " 倍（ホイールで変える）" : "双眼鏡（遠くを見る）"; }
	if ( player.tool.selected == ChaseItem::Umbrella ) { name = is_empty ? "傘 なし" : "傘（落ちる間に押す） 残り " + std::to_string( player.tool.umbrella_count ); }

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

	ss << "体力 " << static_cast< int >( player.health.hp ) << ( player.health.get_wound() == HealthComponent::Wound::Deep ? "（深手 : 歩くのがやっと）" : player.health.get_wound() == HealthComponent::Wound::Hurt ? "（けが : 走れない）" : "" );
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
	else { fade( 1.f - replay::get_time( run ) / 0.12f ); }

	// 逃げ切ったときだけ、拾った硬貨を並べる。拾っていない分は輪郭だけにして、まだ行っていない所があると分かるようにする
	if ( const auto* purse = game.player.entity->get_component< CoinPurseComponent >(); purse && run.end == ChaseRunComponent::End::Escaped )
	{
		int total = 0;
		game.entity_manager.for_each< CoinComponent >( [&] ( core::ecs::EntityId, const CoinComponent& ) { ++total; } );
		constexpr int columns = 20;
		const float unit = size.y / 1080.f, step = 44.f * unit, radius = 15.f * unit;
		auto* draw = ImGui::GetForegroundDrawList();
		if ( total > 0 )
		{
			const float half = ( ( std::min )( columns, total ) * 0.5f + 0.4f ) * step;
			draw->AddRectFilled( ImVec2( size.x * 0.5f - half, 580.f * unit - step * 0.9f ), ImVec2( size.x * 0.5f + half, 580.f * unit + ( ( total - 1 ) / columns + 0.9f ) * step ), IM_COL32( 0, 0, 0, 110 ), 14.f * unit );
		}
		for ( int i = 0; i < total; ++i )
		{
			const int row = i / columns, in_row = ( std::min )( columns, total - row * columns );
			const ImVec2 at( size.x * 0.5f + ( static_cast< float >( i % columns ) - ( in_row - 1 ) * 0.5f ) * step, 580.f * unit + row * step );
			if ( i < purse->count ) { draw->AddCircle( at, radius * 0.66f, IM_COL32( 255, 205, 80, 255 ), 0, radius * 0.72f ); }
			else { draw->AddCircle( at, radius, IM_COL32( 255, 255, 255, 170 ), 0, 2.f * unit ); }
		}
	}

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
	const float time = replay::get_time( run );
	auto* draw = ImGui::GetForegroundDrawList();

	auto to_screen = [&] ( const Vector& p ) -> std::optional< ImVec2 >
	{
		const Vector clip = ( Vector( p.x(), p.y(), p.z(), 1.f ) * frame.view ) * frame.projection;
		if ( clip.w() < 0.05f ) { return std::nullopt; }
		return ImVec2( ( clip.x() / clip.w() * 0.5f + 0.5f ) * size.x, ( 0.5f - clip.y() / clip.w() * 0.5f ) * size.y );
	};

	if ( time < replay::rewind_time )
	{
		// 巻き戻し : 横すじが、下から上へ流れる
		const float strength = std::clamp( ( replay::rewind_time - time ) / 0.25f, 0.f, 1.f );
		draw->AddRectFilled( ImVec2( 0.f, 0.f ), size, IM_COL32( 30, 50, 90, static_cast< int >( 60.f * strength ) ) );
		for ( int i = 0; i < 14; ++i )
		{
			const float k = static_cast< float >( i );
			const float y = ( 1.f - std::fmod( k * 0.6180f + time * ( 1.2f + std::fmod( k * 0.37f, 1.f ) ), 1.f ) ) * size.y, h = ( 2.f + 12.f * std::fmod( k * 0.271f, 1.f ) ) * unit;
			draw->AddRectFilled( ImVec2( 0.f, y ), ImVec2( size.x, y + h ), IM_COL32( 235, 240, 255, static_cast< int >( 70.f * strength ) ) );
		}
	}
	else
	{
		// 止まった時間 : 少し冷たい色
		const float x = std::clamp( ( time - replay::rewind_time ) / 0.2f, 0.f, 1.f );
		draw->AddRectFilled( ImVec2( 0.f, 0.f ), size, IM_COL32( 30, 50, 90, static_cast< int >( 45.f * x ) ) );

		// 音・仕掛け : その場所から、床に沿って輪が広がる
		if ( run.notice.is_heard || ! run.notice.enemy )
		{
			const ImU32 rgb = run.notice.enemy ? IM_COL32( 255, 170, 40, 0 ) : IM_COL32( 255, 40, 25, 0 );
			for ( int ring = 0; ring < 4; ++ring )
			{
				const float radius = replay::get_ring_radius( run, time - 0.16f * static_cast< float >( ring ) );
				const float age = time - replay::rewind_time - replay::turn_time - 0.16f * static_cast< float >( ring );
				const int alpha = static_cast< int >( ( ring == 0 ? 245.f : 150.f ) * std::clamp( ( replay::ring_time + 0.35f - age ) / 0.35f, 0.f, 1.f ) );
				if ( radius <= 0.05f || alpha <= 0 ) { continue; }
				std::optional< ImVec2 > last;
				for ( int i = 0; i <= 64; ++i )
				{
					const float a = 6.2831853f * static_cast< float >( i ) / 64.f;
					const auto p = to_screen( run.notice.place + Vector( std::sin( a ) * radius, 0.05f, std::cos( a ) * radius ) );
					if ( p && last ) { draw->AddLine( * last, * p, rgb | ( static_cast< ImU32 >( alpha ) << IM_COL32_A_SHIFT ), ( ring == 0 ? 9.f : 5.f ) * unit ); }
					last = p;
				}
			}
		}

		// 気づいたロボットの目から、赤い光が届いて、画面が染まる
		const float lit = ( time - replay::get_reveal_time( run ) ) / replay::light_time;
		if ( run.notice.enemy && lit > 0.f )
		{
			const float t = std::clamp( lit, 0.f, 1.f ), spread = t * t * ( 3.f - 2.f * t );
			const float beat = 0.85f + 0.15f * std::cos( ( time - replay::get_reveal_time( run ) ) * 12.f );
			const auto& pose = run.rewind.front().enemies[ * run.notice.enemy ];
			if ( const auto eye = to_screen( pose.position + Vector( 0.f, 1.49f, 0.f ) ) )
			{
				for ( int i = 0; i < 16; ++i )
				{
					const float r = std::pow( static_cast< float >( i + 1 ) / 16.f, 2.2f ) * size.x * 0.9f * spread;
					draw->AddCircleFilled( * eye, r + 3.f * unit, IM_COL32( 255, 30, 15, static_cast< int >( 13.f * beat ) ), 64 );
				}
				for ( int i = 0; i < 14; ++i )
				{
					// 四方へ伸びる光の筋
					const float a = 0.4488f * static_cast< float >( i ) + 0.2f, l = size.x * spread * ( i % 2 ? 0.9f : 0.55f ), w = l * 0.035f;
					const ImVec2 d( std::cos( a ), std::sin( a ) );
					draw->AddTriangleFilled( * eye, ImVec2( eye->x + d.x * l - d.y * w, eye->y + d.y * l + d.x * w ), ImVec2( eye->x + d.x * l + d.y * w, eye->y + d.y * l - d.x * w ), IM_COL32( 255, 70, 40, static_cast< int >( 38.f * beat ) ) );
				}
				draw->AddCircleFilled( * eye, ( 5.f + 6.f * beat ) * unit, IM_COL32( 255, 225, 205, 235 ), 24 );
			}
			draw->AddRectFilled( ImVec2( 0.f, 0.f ), size, IM_COL32( 255, 20, 10, static_cast< int >( 60.f * spread * beat ) ) );
		}
	}

	// 上下の黒い帯 : いまの出来事ではなく、見せ直していると分かるように
	const float bar = size.y * 0.1f * std::clamp( time / 0.25f, 0.f, 1.f );
	draw->AddRectFilled( ImVec2( 0.f, 0.f ), ImVec2( size.x, bar ), IM_COL32( 0, 0, 0, 255 ) );
	draw->AddRectFilled( ImVec2( 0.f, size.y - bar ), size, IM_COL32( 0, 0, 0, 255 ) );
}

void ChaseHudSystem::draw_focus_lines( const chase::Game& game ) const
{
	const auto& tool = game.player.tool;
	const auto* aim = game.player.entity->get_component< ThrowAimComponent >();
	const float tension = std::clamp( ( tool.sling_zoom - 0.05f ) / 0.95f, 0.f, 1.f );    // 引くと集まり、放すとほどける
	if ( ! aim || tension <= 0.01f ) { return; }

	const ImVec2 size = ImGui::GetIO().DisplaySize;
	const float  lock = aim->lock * aim->lock * ( 3.f - 2.f * aim->lock );
	ImVec2 center( size.x * 0.5f, size.y * 0.5f );
	if ( aim->glow > 0.f )
	{
		// 集まる先は、画面の真ん中ではなく、石の当たる所
		const auto& frame = graphics_manager_->get_frame_render_data()->data();
		const Vector clip = ( Vector( aim->place.x(), aim->place.y(), aim->place.z(), 1.f ) * frame.view ) * frame.projection;
		if ( clip.w() > 0.25f )
		{
			const float rate = ( std::min )( 1.f, aim->glow * 2.f );
			center.x += ( ( clip.x() / clip.w() * 0.5f + 0.5f ) * size.x - center.x ) * rate;
			center.y += ( ( 0.5f - clip.y() / clip.w() * 0.5f ) * size.y - center.y ) * rate;
		}
	}

	// 手がぶれてくると、線の先もそろわなくなる
	const float open = size.y * ( 0.46f - 0.14f * tension - 0.17f * lock + 0.08f * tool.get_tremor() * ( 1.f - lock ) );
	const int   count = 150 + static_cast< int >( 80.f * lock ), shot = static_cast< int >( aim->clock * 12.f );    // 1 秒に 12 回、描き直したように変わる
	const float outer = std::hypot( size.x, size.y );
	auto random = [&] ( int i, int salt )
	{
		const float v = std::sin( static_cast< float >( ( i * 127 + salt * 311 + ( shot % 97 ) * 74 ) % 10007 ) * 12.9898f ) * 43758.547f;
		return v - std::floor( v );
	};
	auto* draw = ImGui::GetForegroundDrawList();
	const float unit = size.y / 1080.f;

	// 狙っている所を、少しだけ明るくする
	for ( const float r : { 70.f, 50.f, 32.f } ) { draw->AddCircleFilled( center, r * unit, IM_COL32( 255, 244, 214, static_cast< int >( ( 9.f + 13.f * lock ) * tension ) ), 40 ); }

	// 狙っている一点まで届く、細い線。邪魔にならないよう、数を絞って薄くし、的を捉えたときだけ金色で濃くする。揺らさない（狙う目安になるので）
	constexpr int guide_count = 16;
	for ( int i = 0; i < guide_count; ++i )
	{
		const float a = ( static_cast< float >( i ) + 0.5f ) * 6.2831853f / guide_count;
		const ImVec2 d( std::cos( a ), std::sin( a ) );
		const float from = open * 1.1f, to = 26.f * unit;
		constexpr int parts = 5;    // 外ほど濃く、中心へ薄れる
		for ( int n = 0; n < parts; ++n )
		{
			const float r0 = from + ( to - from ) * static_cast< float >( n ) / parts, r1 = from + ( to - from ) * static_cast< float >( n + 1 ) / parts;
			const float strength = tension * ( 1.f - 0.45f * static_cast< float >( n ) / parts );
			const ImVec2 p0( center.x + d.x * r0, center.y + d.y * r0 ), p1( center.x + d.x * r1, center.y + d.y * r1 );
			draw->AddLine( p0, p1, IM_COL32( 10, 10, 16, static_cast< int >( ( 45.f + 45.f * lock ) * strength ) ), 3.f * unit );
			draw->AddLine( p0, p1, IM_COL32( 255, 250 - static_cast< int >( 45.f * lock ), 235 - static_cast< int >( 165.f * lock ), static_cast< int >( ( 85.f + 120.f * lock ) * strength ) ), 1.4f * unit );
		}
	}

	for ( int i = 0; i < count; ++i )
	{
		const float a = ( static_cast< float >( i ) + random( i, 1 ) ) * 6.2831853f / static_cast< float >( count );
		const float tip = open * ( 1.f + ( 0.75f - 0.35f * lock ) * random( i, 2 ) );
		const float half_angle = ( 0.003f + 0.016f * random( i, 3 ) * random( i, 3 ) ) * ( 1.f + 0.3f * lock );
		const bool  is_white = i % 4 == 0;
		const int   alpha = static_cast< int >( ( is_white ? 200.f : 225.f ) * tension * ( 0.80f + 0.20f * lock ) );
		const auto  at = [&] ( float angle, float r ) { return ImVec2( center.x + std::cos( angle ) * r * 1.25f, center.y + std::sin( angle ) * r ); };    // 横長の画面に合わせて、少し横に広げる
		draw->AddTriangleFilled( at( a, tip ), at( a - half_angle, outer ), at( a + half_angle, outer ), is_white ? IM_COL32( 255, 255, 255, alpha ) : IM_COL32( 12, 12, 20, alpha ) );
	}
}

void ChaseHudSystem::draw_damage( const chase::Game& game ) const
{
	auto& player = game.player;

	// けがをしている間は、画面の縁が赤く、深手なら鼓動に合わせて濃く脈打つ
	if ( const auto wound = player.health.get_wound(); wound != HealthComponent::Wound::None )
	{
		const ImVec2 size = ImGui::GetIO().DisplaySize;
		const bool is_deep = wound == HealthComponent::Wound::Deep;
		const float beat = is_deep ? 0.75f + 0.25f * std::pow( std::abs( std::sin( game.run.clock * 3.6f ) ), 6.f ) : 1.f;
		const float w = size.x * ( is_deep ? 0.30f : 0.14f ), h = size.y * ( is_deep ? 0.34f : 0.16f );
		const ImU32 dark = IM_COL32( 130, 0, 0, static_cast< int >( ( is_deep ? 190.f : 95.f ) * beat ) ), clear = IM_COL32( 130, 0, 0, 0 );
		auto* draw = ImGui::GetForegroundDrawList();
		draw->AddRectFilledMultiColor( ImVec2( 0.f, 0.f ), ImVec2( w, size.y ), dark, clear, clear, dark );
		draw->AddRectFilledMultiColor( ImVec2( size.x - w, 0.f ), size, clear, dark, dark, clear );
		draw->AddRectFilledMultiColor( ImVec2( 0.f, 0.f ), ImVec2( size.x, h ), dark, dark, clear, clear );
		draw->AddRectFilledMultiColor( ImVec2( 0.f, size.y - h ), size, clear, clear, dark, dark );
	}

	float a = 0.f;
	if ( player.health.hit_flash > 0.f )  { a = ( std::max )( a, ( player.health.hit_flash / 0.35f ) * 0.35f ); }    // 弾が当たった
	if ( player.health.fall_flash > 0.f ) { a = ( std::max )( a, ( player.health.fall_flash / 0.5f ) * 0.45f ); }    // 高い所から落ちた
	if ( player.health.hp < 30.f )        { a = ( std::max )( a, ( 1.f - player.health.hp / 30.f ) * 0.22f ); }    // 体力が少ない
	if ( a <= 0.002f ) { return; }

	ImGui::GetForegroundDrawList()->AddRectFilled( ImVec2( 0.f, 0.f ), ImGui::GetIO().DisplaySize, IM_COL32( 200, 20, 20, static_cast< int >( ( std::min )( a, 1.f ) * 255.f ) ) );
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
