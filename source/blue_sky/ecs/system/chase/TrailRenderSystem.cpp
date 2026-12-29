#include "TrailRenderSystem.h"

#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>
#include <imgui.h>
#include <vector>

namespace blue_sky::ecs
{

using core::math::Vector;

void TrailRenderSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }

	const auto&  frame = graphics_manager_->get_frame_render_data()->data();
	const ImVec2 screen = ImGui::GetIO().DisplaySize;
	const Vector eye = found->player.get_eye();
	auto* draw = ImGui::GetBackgroundDrawList();

	/// 画面の上の 1 点と、1m がそこで何画素か
	struct Spot { ImVec2 at; float scale; bool is_valid; };
	auto to_screen = [&] ( const Vector& p ) -> Spot
	{
		const Vector clip = ( Vector( p.x(), p.y(), p.z(), 1.f ) * frame.view ) * frame.projection;
		if ( clip.w() < 0.6f ) { return { {}, 0.f, false }; }
		return { ImVec2( ( clip.x() / clip.w() * 0.5f + 0.5f ) * screen.x, ( 0.5f - clip.y() / clip.w() * 0.5f ) * screen.y ), screen.y * 0.7f / clip.w(), true };
	};
	// 空気の筋は、古いほど上へ流れ、ゆっくり波打つ
	auto drift = [] ( const TrailComponent::Point& p )
	{
		const float a = p.age * p.age;
		return p.position + Vector( 0.05f * a * std::sin( p.position.z() * 1.7f + p.age * 3.f ), 0.10f * a, 0.05f * a * std::sin( p.position.x() * 1.7f + p.age * 3.f ) );
	};

	// 真ん中が濃く、両側へ薄れる帯。隣の区切りと同じ頂点でつなぐので、継ぎ目が出ない
	struct Section { ImVec2 at; float width, alpha; bool is_valid; };
	auto draw_band = [&] ( const Section& a, const Section& b, const ImVec2& side_a, const ImVec2& side_b, float spread, float strength )
	{
		auto color = [] ( float alpha ) { return IM_COL32( 248, 251, 255, static_cast< int >( std::clamp( alpha, 0.f, 1.f ) * 255.f ) ); };
		const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
		for ( const float side : { -1.f, 1.f } )
		{
			const float wa = a.width * spread * side, wb = b.width * spread * side;
			const ImVec2 edge_a( a.at.x + side_a.x * wa, a.at.y + side_a.y * wa ), edge_b( b.at.x + side_b.x * wb, b.at.y + side_b.y * wb );
			draw->PrimReserve( 6, 4 );
			const auto base = static_cast< ImDrawIdx >( draw->_VtxCurrentIdx );
			for ( const int index : { 0, 1, 2, 0, 2, 3 } ) { draw->PrimWriteIdx( static_cast< ImDrawIdx >( base + index ) ); }
			draw->PrimWriteVtx( a.at, uv, color( a.alpha * strength ) );
			draw->PrimWriteVtx( b.at, uv, color( b.alpha * strength ) );
			draw->PrimWriteVtx( edge_b, uv, color( 0.f ) );
			draw->PrimWriteVtx( edge_a, uv, color( 0.f ) );
		}
	};

	std::vector< Section > sections;
	for ( auto& [ id, tuple ] : get_component_list() )
	{
		const auto& points = std::get< TrailComponent* >( tuple )->points;
		sections.clear();
		for ( const auto& p : points )
		{
			const Vector place = drift( p );
			const Spot spot = to_screen( place );
			const float t = std::clamp( p.age / TrailComponent::life, 0.f, 1.f );
			const bool is_seen = spot.is_valid && ! physics_manager_->ray_test_closest( eye, place, & found->player.body.handle ).hit;
			sections.push_back( { spot.at, ( std::max )( 2.f * screen.y / 1080.f, ( 0.030f + 0.080f * t ) * spot.scale ), ( 1.f - t ) * ( 1.f - t ), is_seen } );
		}

		/// その点での、帯の横の向き（前後の点から決める）
		auto side = [&] ( std::size_t i )
		{
			const std::size_t from = i > 0 && ! points[ i ].is_start && sections[ i - 1 ].is_valid ? i - 1 : i, to = i + 1 < points.size() && ! points[ i + 1 ].is_start && sections[ i + 1 ].is_valid ? i + 1 : i;
			const float x = sections[ to ].at.x - sections[ from ].at.x, y = sections[ to ].at.y - sections[ from ].at.y, length = ( std::max )( 0.001f, std::hypot( x, y ) );
			return ImVec2( - y / length, x / length );
		};
		for ( std::size_t i = 1; i < sections.size(); ++i )
		{
			const auto &a = sections[ i - 1 ], &b = sections[ i ];
			if ( points[ i ].is_start || ! a.is_valid || ! b.is_valid ) { continue; }
			const ImVec2 side_a = side( i - 1 ), side_b = side( i );
			draw_band( a, b, side_a, side_b, 1.6f, 0.38f );
			draw_band( a, b, side_a, side_b, 0.6f, 0.75f );
		}
	}
}

} // namespace blue_sky::ecs
