#include "FocusOutlineSystem.h"

#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/ecs/component/chase/GlowComponent.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>
#include <imgui.h>

namespace blue_sky::ecs
{

using core::math::Vector;

void FocusOutlineSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;

	const auto&  frame = graphics_manager_->get_frame_render_data()->data();
	const ImVec2 size  = ImGui::GetIO().DisplaySize;
	const float  unit  = size.y / 1080.f;

	auto cross = [] ( const ImVec2& o, const ImVec2& a, const ImVec2& b ) { return ( a.x - o.x ) * ( b.y - o.y ) - ( a.y - o.y ) * ( b.x - o.x ); };

	for ( std::size_t object = 0; object < player.focus.glow.size(); ++object )
	{
		if ( player.focus.glow[ object ] <= 0.f ) { continue; }

		// 部品ごとに、画面での外形（凸の多角形）を作る
		std::vector< std::vector< ImVec2 > > hulls;
		game.entity_manager.for_each< GlowComponent, core::ecs::TransformComponent >( [&] ( core::ecs::EntityId, const GlowComponent& part, const core::ecs::TransformComponent& transform )
		{
			if ( part.object != object ) { return; }

			const Vector position = transform.transform.get_position();
			const Vector forward  = transform.transform.forward();
			const Vector right    = transform.transform.right();
			const Vector up       = transform.transform.up();
			const Vector scale = transform.scale;

			std::vector< ImVec2 > points;
			for ( int i = 0; i < 8; ++i )
			{
				const Vector corner = position + right * ( ( i & 1 ? 0.5f : -0.5f ) * scale.x() ) + forward * ( ( i & 2 ? 0.5f : -0.5f ) * scale.z() ) + up * ( ( part.bottom + ( i & 4 ? 1.f : 0.f ) ) * scale.y() );
				const Vector clip = ( Vector( corner.x(), corner.y(), corner.z(), 1.f ) * frame.view ) * frame.projection;
				if ( clip.w() < 0.05f ) { break; }    // 目の後ろへ回り込む物は、輪郭を出さない（表面の明るさだけ）
				points.push_back( ImVec2( ( clip.x() / clip.w() * 0.5f + 0.5f ) * size.x, ( 0.5f - clip.y() / clip.w() * 0.5f ) * size.y ) );
			}
			if ( points.size() < 8 ) { return; }

			std::sort( points.begin(), points.end(), [] ( const ImVec2& a, const ImVec2& b ) { return a.x < b.x || ( a.x == b.x && a.y < b.y ); } );
			std::vector< ImVec2 > hull;
			for ( int pass = 0; pass < 2; ++pass )
			{
				const std::size_t base = hull.size();
				for ( const auto& point : points )
				{
					while ( hull.size() >= base + 2 && cross( hull[ hull.size() - 2 ], hull.back(), point ) <= 0.f ) { hull.pop_back(); }
					hull.push_back( point );
				}
				hull.pop_back();
				std::reverse( points.begin(), points.end() );
			}
			hulls.push_back( hull );
		} );

		auto is_inside_other = [&] ( const ImVec2& point, std::size_t own )
		{
			for ( std::size_t h = 0; h < hulls.size(); ++h )
			{
				if ( h == own ) { continue; }
				bool is_inside = true;
				for ( std::size_t i = 0; i < hulls[ h ].size() && is_inside; ++i ) { is_inside = cross( hulls[ h ][ i ], hulls[ h ][ ( i + 1 ) % hulls[ h ].size() ], point ) > 0.f; }
				if ( is_inside ) { return true; }
			}
			return false;
		};

		// 細い芯から外へ、薄く広くにじませる。部品どうしが重なる内側の線は出さない
		struct Stroke { float width, alpha; };
		constexpr Stroke strokes[] = { { 26.f, 0.05f }, { 16.f, 0.08f }, { 8.f, 0.16f }, { 2.5f, 0.75f } };
		const float strength = player.focus.glow[ object ] * ( 0.88f + 0.12f * std::sin( player.focus.glow_clock * 3.f ) );
		auto* draw = ImGui::GetForegroundDrawList();

		for ( std::size_t h = 0; h < hulls.size(); ++h )
		{
			std::vector< std::vector< ImVec2 > > lines( 1 );
			for ( std::size_t i = 0; i < hulls[ h ].size(); ++i )
			{
				constexpr int steps = 16;
				const ImVec2 a = hulls[ h ][ i ], b = hulls[ h ][ ( i + 1 ) % hulls[ h ].size() ];
				for ( int n = 0; n < steps; ++n )
				{
					auto at = [&] ( float t ) { return ImVec2( a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t ); };
					if ( is_inside_other( at( ( n + 0.5f ) / steps ), h ) ) { if ( ! lines.back().empty() ) { lines.emplace_back(); } continue; }
					if ( lines.back().empty() ) { lines.back().push_back( at( static_cast< float >( n ) / steps ) ); }
					lines.back().push_back( at( ( n + 1.f ) / steps ) );
				}
			}

			for ( const auto& line : lines )
			{
				if ( line.size() < 2 ) { continue; }
				for ( const auto& s : strokes ) { draw->AddPolyline( line.data(), static_cast< int >( line.size() ), IM_COL32( 255, 232, 184, static_cast< int >( 255.f * s.alpha * strength ) ), 0, s.width * unit ); }
			}
		}
	}
}

} // namespace blue_sky::ecs
