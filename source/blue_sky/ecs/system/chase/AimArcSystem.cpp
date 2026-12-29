#include "AimArcSystem.h"

#include <blue_sky/ecs/chase/Throwing.h>
#include <blue_sky/ecs/component/chase/AimArcComponent.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void AimArcSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;
	auto& tool = player.tool;
	auto* arc = player.entity->get_component< AimArcComponent >();
	if ( ! arc ) { return; }

	arc->clock += time_manager_->get_delta_time();
	arc->target.reset();

	// 見せる道の強さ : ためている分・持っているだけのとき・すぐ離した後の「長く押すとこうなる」
	const bool is_hint = tool.hint_timer > 0.f && game.is_playing() && player.hiding.phase == HidingComponent::Phase::None;
	const bool is_shown = is_hint || throwing::can_throw( game );
	float charge = tool.charge, size = 1.f;
	if ( is_hint )
	{
		const float t = 1.f - tool.hint_timer / ToolComponent::hint_time;
		charge = std::clamp( t / 0.75f, 0.f, 1.f );
		size = std::clamp( ( 1.f - t ) / 0.2f, 0.f, 1.f );
	}
	else if ( ! tool.is_charging )
	{
		size = 0.6f;
		charge = tool.has_held ? 0.f : 0.16f * ( 0.5f - 0.5f * std::cos( arc->clock * 3.4f ) );
	}

	std::size_t used = 0;
	bool has_ring = false;
	auto* ring = chase::find_transform( game, arc->ring );
	if ( is_shown )
	{
		const auto launch = throwing::get_launch( * physics_manager_, player, is_hint ? tool.hint_item : tool.selected, charge );
		const bool is_sling = ( is_hint ? tool.hint_item : tool.selected ) == ChaseItem::Slingshot;

		// 何かに当たるまでの道を調べる
		constexpr float interval = 0.04f, longest = 3.2f;
		float end = longest;
		Vector last = launch.from;
		for ( float t = interval; t < longest; t += interval )
		{
			const Vector p = launch.at( t );
			const auto hit = physics_manager_->ray_test_closest( last, p, & player.body.handle );
			const Vector stop = hit.hit ? hit.point : p;
			if ( is_sling && ! is_hint )
			{
				if ( const auto enemy = throwing::find_switch( game, last, stop ) )
				{
					arc->target = enemy;
					end = t;
					break;
				}
			}
			if ( hit.hit )
			{
				end = t - interval * ( 1.f - hit.fraction );
				if ( ring )
				{
					const float distance = ( hit.point - launch.from ).length();
					const float s = std::clamp( 0.22f + distance * 0.045f, 0.28f, 1.6f ) * size * ( 1.f + 0.08f * std::sin( arc->clock * 7.f ) );
					core::math::Quaternion q;
					q.set_yaw_pitch_roll( std::atan2( hit.normal.x(), hit.normal.z() ), std::acos( std::clamp( hit.normal.y(), -1.f, 1.f ) ), 0.f );
					ring->transform.set_rotation( q );
					ring->transform.set_position( hit.point + hit.normal * 0.03f );
					ring->scale = Vector( s, s, s );
					has_ring = true;
				}
				break;
			}
			last = p;
		}

		// 粒は、投げる向きへ流れる
		const float count = static_cast< float >( arc->beads.size() );
		const float flow = std::fmod( arc->clock * 1.6f, 1.f );
		for ( ; used < arc->beads.size(); ++used )
		{
			auto* bead = chase::find_transform( game, arc->beads[ used ] );
			if ( ! bead ) { continue; }
			const float u = ( static_cast< float >( used ) + flow ) / count;
			const Vector p = launch.at( end * u );
			const float distance = ( p - player.get_eye() ).length();
			const float s = std::clamp( distance * 0.017f, 0.012f, 0.26f ) * size * std::clamp( u * 6.f, 0.f, 1.f );
			bead->transform.set_position( p );
			bead->scale = Vector( s, s, s );
		}
	}

	const Vector underground( 0.f, -1000.f, 0.f );
	for ( ; used < arc->beads.size(); ++used ) { if ( auto* bead = chase::find_transform( game, arc->beads[ used ] ) ) { bead->transform.set_position( underground ); } }
	if ( ring && ! has_ring ) { ring->transform.set_position( underground ); }

	// 色 : 弱いうちは白、強くなるほど橙。スイッチに当たる道は赤
	if ( auto* shader = graphics_manager_ ? graphics_manager_->resolve_shader( arc->shader ) : nullptr )
	{
		shader->set_color( "color", arc->target ? core::Color( 2.2f, 0.35f, 0.25f, 1.f ) : core::Color( 1.7f, 1.6f - 0.75f * charge, 1.35f - 1.15f * charge, 1.f ) );
	}
}

} // namespace blue_sky::ecs
