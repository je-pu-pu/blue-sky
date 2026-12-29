#include "ThrowAimSystem.h"

#include <blue_sky/ecs/chase/Throwing.h>
#include <blue_sky/ecs/component/chase/ThrowAimComponent.h>
#include <blue_sky/graphics/GraphicsManager.h>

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
				// パチンコは手元で狙うので、光は出さない。背中のスイッチに当たるときだけ、スイッチが光る
				if ( ( aim->target = throwing::find_switch( game, last, hit.hit ? hit.point : p ) ) ) { break; }
			}
			else if ( hit.hit )
			{
				aim->place = hit.point + hit.normal * 0.03f;
				goal = is_hint || tool.is_charging ? 0.75f + 0.25f * charge : 0.35f;
			}
			if ( hit.hit ) { break; }
			last = p;
		}
	}
	aim->glow = goal > aim->glow ? ( std::min )( goal, aim->glow + dt / 0.15f ) : ( std::max )( goal, aim->glow - dt / 0.25f );

	if ( graphics_manager_ )
	{
		const float distance = ( aim->place - player.get_eye() ).length();
		graphics_manager_->set_glow_spot( aim->place, std::clamp( 0.35f + distance * 0.055f, 0.45f, 2.f ), aim->glow * ( 0.80f + 0.10f * std::sin( aim->clock * 3.f ) ) );
	}
}

} // namespace blue_sky::ecs
