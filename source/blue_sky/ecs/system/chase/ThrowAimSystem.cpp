#include "ThrowAimSystem.h"

#include <blue_sky/ecs/chase/RobotLook.h>
#include <blue_sky/ecs/chase/Throwing.h>
#include <blue_sky/ecs/component/chase/ThrowAimComponent.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void ThrowAimSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;
	const auto& tool = player.tool;
	auto* aim = player.entity->get_component< ThrowAimComponent >();
	if ( ! aim ) { return; }

	const float dt = time_manager_->get_delta_time();
	aim->clock += dt;
	aim->target.reset();

	const bool is_hint = tool.hint_timer > 0.f && game.is_playing() && player.hiding.phase == HidingComponent::Phase::None;
	const ChaseItem item = is_hint ? tool.hint_item : tool.selected;
	const float charge = is_hint ? std::clamp( ( 1.f - tool.hint_timer / ToolComponent::hint_time ) / 0.75f, 0.f, 1.f ) : tool.charge;
	float goal = 0.f;
	if ( is_hint || throwing::can_throw( game ) )
	{
		// 何かに当たるまでの道を調べる
		constexpr float interval = 0.04f, longest = 3.2f;
		const auto launch = throwing::get_launch( * physics_manager_, player, item, charge );
		Vector last = launch.from;
		for ( float t = interval; t < longest; t += interval )
		{
			const Vector p = launch.at( t );
			const auto hit = physics_manager_->ray_test_closest( last, p, & player.body.handle );
			if ( item == ChaseItem::Slingshot )
			{
				// パチンコは、引いている間だけ、石の当たる所を小さな輪で示す。背中のスイッチに当たるなら、スイッチを囲む
				aim->target = throwing::find_switch( game, last, hit.hit ? hit.point : p );
				if ( tool.is_charging && ( aim->target || hit.hit ) )
				{
					const auto* enemy = aim->target ? & game.enemies[ * aim->target ] : nullptr;
					const Vector back = enemy ? enemy->transform.transform.forward() * -1.f : hit.normal;
					aim->place = enemy ? robot::get_switch_position( enemy->transform.transform.get_position(), enemy->transform.transform.forward(), enemy->body.size ) + back * 0.06f : hit.point + back * 0.03f;
					aim->normal = back;
					aim->radius = enemy ? 0.24f : std::clamp( 0.05f + ( aim->place - launch.from ).length() * 0.008f, 0.07f, 0.35f );
					goal = tool.sling_zoom;
				}
				if ( aim->target ) { break; }
			}
			else if ( hit.hit )
			{
				aim->place = hit.point + hit.normal * 0.03f;
				aim->normal = hit.normal;
				aim->radius = std::clamp( 0.2f + ( aim->place - player.get_eye() ).length() * 0.03f, 0.24f, 0.9f );
				goal = is_hint || tool.is_charging ? 0.85f + 0.15f * charge : 0.6f;
			}
			if ( hit.hit ) { break; }
			last = p;
		}
	}
	aim->glow = goal > aim->glow ? ( std::min )( goal, aim->glow + dt / 0.15f ) : ( std::max )( goal, aim->glow - dt / 0.25f );

	aim->lock = std::clamp( aim->lock + ( aim->target && tool.is_charging ? dt / 0.12f : - dt / 0.2f ), 0.f, 1.f );
}

} // namespace blue_sky::ecs
