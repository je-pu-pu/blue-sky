#include "FocusOutlineSystem.h"

#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/ecs/chase/GlowLine.h>
#include <blue_sky/ecs/component/chase/GlowComponent.h>
#include <blue_sky/ecs/component/chase/ThrowAimComponent.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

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
	draw_landing( game );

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
			const std::size_t count = part.outline.empty() ? 8 : part.outline.size();
			for ( std::size_t i = 0; i < count; ++i )
			{
				const Vector local = part.outline.empty() ? Vector( i & 1 ? 0.5f : -0.5f, part.bottom + ( i & 4 ? 1.f : 0.f ), i & 2 ? 0.5f : -0.5f ) : part.outline[ i ];
				const Vector corner = position + right * ( local.x() * scale.x() ) + forward * ( local.z() * scale.z() ) + up * ( local.y() * scale.y() );
				const Vector clip = ( Vector( corner.x(), corner.y(), corner.z(), 1.f ) * frame.view ) * frame.projection;
				if ( clip.w() < 0.05f ) { return; }    // 目の後ろへ回り込む物は、輪郭を出さない（表面の明るさだけ）
				points.push_back( ImVec2( ( clip.x() / clip.w() * 0.5f + 0.5f ) * size.x, ( 0.5f - clip.y() / clip.w() * 0.5f ) * size.y ) );
			}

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

		// 部品どうしが重なる内側の線は出さない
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
				glow_line::draw( draw, line, false, strength, unit );
			}
		}
	}
}

void FocusOutlineSystem::draw_landing( const chase::Game& game ) const
{
	const auto* aim = game.player.entity->get_component< ThrowAimComponent >();
	if ( ! aim || aim->glow <= 0.f ) { return; }

	const Vector eye = game.player.get_eye();
	if ( physics_manager_->ray_test_closest( eye, aim->place, & game.player.body.handle ).hit ) { return; }

	// 当たる面に沿った輪。面そのものは明るくしない（照らされているように見えるため）
	const Vector& n = aim->normal;
	const Vector side = ( std::abs( n.y() ) > 0.7f ? Vector( 1.f, 0.f, 0.f ) : Vector( 0.f, 1.f, 0.f ) ).cross( n ).normalize();
	const Vector along = n.cross( side );

	const auto&  frame = graphics_manager_->get_frame_render_data()->data();
	const ImVec2 size  = ImGui::GetIO().DisplaySize;
	const float  unit  = size.y / 1080.f;

	// 遠くの物を狙うときも、輪が小さくなりすぎないようにする
	const Vector middle = ( Vector( aim->place.x(), aim->place.y(), aim->place.z(), 1.f ) * frame.view ) * frame.projection;
	if ( middle.w() < 0.05f ) { return; }
	const float half_fov = game.player.camera.fov * 3.14159265f / 360.f;
	const float pixels = size.y * 0.5f / std::tan( half_fov ) / middle.w();    // 1m が何画素か
	const float radius = ( std::max )( aim->radius, 20.f * unit / pixels );
	auto draw_ring = [&] ( float r, float strength, float width )
	{
		constexpr int count = 40;
		std::vector< ImVec2 > points;
		for ( int i = 0; i < count; ++i )
		{
			const float a = 6.2831853f * static_cast< float >( i ) / count;
			const Vector p = aim->place + side * ( std::cos( a ) * r ) + along * ( std::sin( a ) * r );
			const Vector clip = ( Vector( p.x(), p.y(), p.z(), 1.f ) * frame.view ) * frame.projection;
			if ( clip.w() < 0.05f ) { return; }
			points.push_back( ImVec2( ( clip.x() / clip.w() * 0.5f + 0.5f ) * size.x, ( 0.5f - clip.y() / clip.w() * 0.5f ) * size.y ) );
		}
		glow_line::draw( ImGui::GetForegroundDrawList(), points, true, strength, width * unit, aim->lock );
	};
	draw_ring( radius, aim->glow * ( 0.88f + 0.12f * std::sin( aim->clock * 3.f ) ), 1.6f );

	if ( aim->lock > 0.f )
	{
		// 的を捉えた : 外から寄ってきて、二重の輪になる
		draw_ring( radius * ( 2.6f - 1.1f * aim->lock ), aim->glow * aim->lock, 1.6f );
		return;
	}

	// 外へ広がって消える波。灯りではなく、演出だと分かるように
	const float wave = std::fmod( aim->clock, 1.1f ) / 1.1f;
	draw_ring( radius * ( 1.f + 0.7f * wave ), aim->glow * ( 1.f - wave ) * 0.7f, 1.1f );
}

} // namespace blue_sky::ecs
