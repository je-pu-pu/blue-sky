#include "CanThrowSystem.h"

#include <blue_sky/DebugLog.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/component/chase/NoisePropComponent.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void CanThrowSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;
	auto& tool = player.tool;

	const bool can_throw = game.is_playing() && tool.held_can && tool.selected == ChaseItem::Can && player.hiding.phase == HidingComponent::Phase::None && ! tool.carried;
	if ( ! can_throw ) { tool.is_charging = false; tool.charge = 0.f; return; }

	if ( ! tool.is_charging )
	{
		tool.is_charging = player.input.use;
		tool.charge = 0.f;
	}
	else if ( player.input.interact )
	{
		player.input.interact = false;    // やめるための右クリックで、物に働きかけない
		tool.is_charging = false;
		tool.charge = 0.f;
	}
	else if ( player.input.use_held )
	{
		constexpr float charge_time = 1.f;
		tool.charge = ( std::min )( 1.f, tool.charge + time_manager_->get_delta_time() / charge_time );
	}
	else
	{
		throw_can( game );
	}
}

float CanThrowSystem::get_throw_speed( float charge )
{
	return 2.f + 10.5f * std::pow( std::clamp( charge, 0.f, 1.f ), 1.2f );    // 足元に転がす .. 建物の向こう・屋根の上
}

void CanThrowSystem::throw_can( chase::Game& game ) const
{
	auto& player = game.player;
	auto& tool = player.tool;

	auto* entity = game.entity_manager.find( * tool.held_can );
	const float charge = tool.charge;
	tool.held_can.reset();
	tool.is_charging = false;
	tool.charge = 0.f;
	tool.selected = ChaseItem::None;
	tool.switch_timer = 0.15f;
	if ( ! entity ) { return; }

	// 見ている向きより少し上へ。強く投げるほど、山なりになる
	const float pitch = ( std::max )( -1.3f, player.fps.pitch - 0.08f - 0.22f * charge );
	const Vector direction( std::sin( player.fps.yaw ) * std::cos( pitch ), - std::sin( pitch ), std::cos( player.fps.yaw ) * std::cos( pitch ) );

	// 壁に体を寄せていても、壁の向こうへは出さない
	const Vector eye = player.get_eye() - Vector( 0.f, 0.12f, 0.f );
	const float reach = physics_manager_->ray_test_closest( eye, eye + direction * 0.55f, & player.body.handle ).hit ? 0.f : 0.45f;

	auto* can = entity->get_component< NoisePropComponent >();
	can->is_held = false;
	can->is_moving = true;
	can->touch_timer = 0.8f;
	can->velocity = direction * get_throw_speed( charge );
	entity->get_component< core::ecs::TransformComponent >()->transform.set_position( eye + direction * reach );

	sound_request::play_at_volume( player.entity, "can-throw", 0.4f + 0.6f * charge );
	debug_log( "[追いかけっこ] 空き缶を投げた（強さ " + std::to_string( static_cast< int >( charge * 100.f ) ) + "%）" );
}

} // namespace blue_sky::ecs
