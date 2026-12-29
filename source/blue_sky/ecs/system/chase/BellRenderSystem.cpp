#include "BellRenderSystem.h"

#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/ecs/chase/BellWave.h>
#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/chase/GlowLine.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>
#include <imgui.h>
#include <optional>
#include <vector>

namespace blue_sky::ecs
{

using core::math::Vector;

void BellRenderSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || found->run.is_replaying ) { return; }

	const auto&  frame = graphics_manager_->get_frame_render_data()->data();
	const ImVec2 screen = ImGui::GetIO().DisplaySize;
	const float  unit = screen.y / 1080.f;
	const Vector eye = found->player.get_eye();
	auto* draw = ImGui::GetBackgroundDrawList();

	auto to_screen = [&] ( const Vector& p ) -> std::optional< ImVec2 >
	{
		const Vector clip = ( Vector( p.x(), p.y(), p.z(), 1.f ) * frame.view ) * frame.projection;
		if ( clip.w() < 0.6f ) { return std::nullopt; }
		return ImVec2( ( clip.x() / clip.w() * 0.5f + 0.5f ) * screen.x, ( 0.5f - clip.y() / clip.w() * 0.5f ) * screen.y );
	};
	auto is_open = [&] ( const Vector& p ) { return ! physics_manager_->ray_test_closest( eye, p, & found->player.body.handle ).hit; };

	float edge = 0.f;
	std::vector< ImVec2 > line;
	for ( auto& [ id, tuple ] : get_component_list() )
	{
		const auto& bell = * std::get< BellComponent* >( tuple );
		if ( bell_wave::get_age( bell, bell_wave::toll_count - 1 ) * bell_wave::speed > bell_wave::get_reach( bell ) + bell_wave::speed ) { continue; }    // 最後の波も、消えた

		const auto& transform = std::get< core::ecs::TransformComponent* >( tuple )->transform;
		const Vector center = transform.get_position() - Vector( 0.f, BellComponent::drop * bell.size, 0.f );
		edge = ( std::max )( edge, bell_wave::get_shake( bell, ( center - eye ).length() ) * ( std::min )( 1.f, 0.55f * bell.size ) );

		for ( int toll = 0; toll < bell_wave::toll_count; ++toll )
		{
			const float age = bell_wave::get_age( bell, toll );
			if ( age < 0.f ) { continue; }

			// 広がる輪 : 前の濃い輪と、すぐ後ろの淡い輪
			for ( const float delay : { 0.f, 0.07f, 0.14f } )
			{
				const float radius = ( age - delay ) * bell_wave::speed;
				const float strength = std::pow( bell_wave::get_strength( bell, toll, radius ), 0.6f ) * ( delay > 0.f ? 0.4f : 1.f );
				if ( radius < 0.3f || strength <= 0.02f ) { continue; }

				constexpr int count = 72;
				line.clear();
				auto flush = [&] { if ( line.size() > 1 ) { glow_line::draw( draw, line, false, strength, unit * ( delay > 0.f ? 1.4f : 2.6f ), 0.8f ); } line.clear(); };
				for ( int i = 0; i <= count; ++i )
				{
					const float a = 6.2831853f * static_cast< float >( i ) / count;
					const Vector p = center + Vector( std::sin( a ) * radius, 0.f, std::cos( a ) * radius );
					const auto at = to_screen( p );
					if ( at && at->x > -screen.x && at->x < screen.x * 2.f && at->y > -screen.y && at->y < screen.y * 2.f && is_open( p ) ) { line.push_back( * at ); }
					else { flush(); }
				}
				flush();
			}

			// 鳴った瞬間、鐘のまわりへ飛ぶ短い線
			constexpr float burst_time = 0.45f;
			const auto middle = to_screen( center );
			if ( age < burst_time && middle && is_open( center + ( eye - center ) * ( ( std::min )( 0.9f, bell.size / ( std::max )( 0.1f, ( eye - center ).length() ) ) ) ) )
			{
				const float t = age / burst_time, scale = ( std::max )( 16.f * unit, screen.y * 0.7f * bell.size * 0.45f / ( std::max )( 1.f, ( center - eye ).length() ) );
				for ( int i = 0; i < 14; ++i )
				{
					const float a = 6.2831853f * ( static_cast< float >( i ) + 0.5f * static_cast< float >( toll % 2 ) ) / 14.f, length = i % 2 ? 1.f : 1.7f;
					const float from = scale * ( 1.6f + 2.2f * std::sqrt( t ) ), to = from + scale * length * ( 1.f - t );
					line = { { middle->x + std::sin( a ) * from, middle->y + std::cos( a ) * from }, { middle->x + std::sin( a ) * to, middle->y + std::cos( a ) * to } };
					glow_line::draw( draw, line, false, ( 1.f - t ) * bell_wave::toll_levels[ toll ], unit * 2.2f, 0.8f );
				}
				line.clear();
			}
		}
	}

	// 波が届いた : 画面のふちが、淡い金色に光る
	if ( edge > 0.f )
	{
		const ImU32 on = IM_COL32( 255, 205, 90, static_cast< int >( 120.f * edge ) ), off = IM_COL32( 255, 205, 90, 0 );
		const float w = screen.x * 0.22f, h = screen.y * 0.26f;
		draw->AddRectFilledMultiColor( { 0.f, 0.f }, { w, screen.y }, on, off, off, on );
		draw->AddRectFilledMultiColor( { screen.x - w, 0.f }, screen, off, on, on, off );
		draw->AddRectFilledMultiColor( { 0.f, 0.f }, { screen.x, h }, on, on, off, off );
		draw->AddRectFilledMultiColor( { 0.f, screen.y - h }, screen, off, off, on, on );
	}
}

} // namespace blue_sky::ecs
