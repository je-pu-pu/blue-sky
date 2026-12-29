#include "ThrowSystem.h"

#include <blue_sky/DebugLog.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/chase/Throwing.h>
#include <blue_sky/ecs/component/chase/NoisePropComponent.h>
#include <blue_sky/ecs/component/chase/ThrownItemComponent.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void ThrowSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;
	auto& tool = player.tool;

	const float dt = time_manager_->get_delta_time();
	tool.hint_timer = ( std::max )( 0.f, tool.hint_timer - dt );
	strain_arm( game, dt );

	if ( ! throwing::can_throw( game ) || ( tool.is_charging && tool.charge_item != tool.selected ) ) { stop_charge( game ); return; }

	if ( ! tool.is_charging )
	{
		tool.is_charging = player.input.use;
		tool.charge_item = tool.selected;
		tool.charge = 0.f;
		if ( tool.is_charging ) { tool.hint_timer = 0.f; if ( tool.selected == ChaseItem::Slingshot ) { sound_request::play( player.entity, "sling-pull" ); } }
	}
	else if ( player.input.interact )
	{
		player.input.interact = false;    // やめるための右クリックで、物に働きかけない
		stop_charge( game );
	}
	else if ( player.input.use_held )
	{
		constexpr float charge_time = 1.f;
		tool.charge = ( std::min )( 1.f, tool.charge + dt / charge_time );
	}
	else
	{
		throw_item( game );
	}
}

void ThrowSystem::strain_arm( chase::Game& game, float dt ) const
{
	auto& player = game.player;
	auto& tool = player.tool;

	if ( ! tool.is_charging || tool.charge_item != ChaseItem::Slingshot )
	{
		tool.arm_strain = ( std::max )( 0.f, tool.arm_strain - dt * 2.5f );    // すぐに引き直すと、疲れが残っている
		tool.aim_shake[ 0 ] = tool.aim_shake[ 1 ] = 0.f;
		return;
	}

	tool.arm_strain += dt;
	if ( tool.arm_strain >= ToolComponent::tire_time )
	{
		// 石は飛ばず、構えが解ける。狙い直すには、もう一度引く
		stop_charge( game );
		sound_request::play( player.entity, "sling-slack" );
		return;
	}

	// 狙いそのものがずれる（照準は画面の真ん中なので、見えたとおりに飛ぶ）。しゃがむと、少し安定する
	const float tremor = tool.get_tremor(), size = 0.035f * tremor * tremor * ( player.posture.is_crouched ? 0.6f : 1.f ), t = tool.arm_strain;
	const float shake[ 2 ] = { size * ( 0.65f * std::sin( t * 5.3f ) + 0.35f * std::sin( t * 17.f ) ), size * ( 0.65f * std::sin( t * 4.1f + 1.f ) + 0.35f * std::sin( t * 21.f ) ) };
	player.fps.yaw   += shake[ 0 ] - tool.aim_shake[ 0 ];
	player.fps.pitch += shake[ 1 ] - tool.aim_shake[ 1 ];
	tool.aim_shake[ 0 ] = shake[ 0 ];
	tool.aim_shake[ 1 ] = shake[ 1 ];
}

void ThrowSystem::stop_charge( chase::Game& game ) const
{
	auto& tool = game.player.tool;
	if ( tool.is_charging && tool.charge_item == ChaseItem::Slingshot ) { sound_request::stop( game.player.entity, "sling-pull" ); }
	tool.is_charging = false;
	tool.charge = 0.f;
}

void ThrowSystem::throw_item( chase::Game& game ) const
{
	auto& player = game.player;
	auto& tool = player.tool;

	const ChaseItem item = tool.selected;
	const float charge = tool.charge;
	const auto launch = throwing::get_launch( * physics_manager_, player, item, charge );
	stop_charge( game );

	if ( item == ChaseItem::Can )
	{
		auto* entity = game.entity_manager.find( * tool.held_can );
		tool.held_can.reset();
		tool.selected = ChaseItem::None;
		tool.switch_timer = 0.15f;
		if ( ! entity ) { return; }

		auto* can = entity->get_component< NoisePropComponent >();
		can->is_held = false;
		can->is_moving = true;
		can->touch_timer = 0.8f;
		can->velocity = launch.velocity;
		entity->get_component< core::ecs::TransformComponent >()->transform.set_position( launch.from );
	}
	else
	{
		// 使っていない物を 1 つ選んで飛ばす
		ThrownItemComponent* thrown = nullptr;
		core::ecs::TransformComponent* transform = nullptr;
		game.entity_manager.for_each< ThrownItemComponent, core::ecs::TransformComponent >( [&] ( core::ecs::EntityId, ThrownItemComponent& t, core::ecs::TransformComponent& p )
		{
			if ( ! thrown && t.item == item && t.phase == ThrownItemComponent::Phase::Rest ) { thrown = & t; transform = & p; }
		} );
		if ( ! thrown ) { return; }

		if ( item == ChaseItem::Firework )  { --tool.firework_count; }
		if ( item == ChaseItem::Smoke )     { --tool.smoke_count; }
		if ( item == ChaseItem::Slingshot ) { --tool.stone_count; }
		thrown->phase = ThrownItemComponent::Phase::Flying;
		thrown->velocity = launch.velocity;
		thrown->gravity = launch.gravity;
		thrown->thrown_from = player.get_position();
		thrown->timer = 6.f;
		thrown->yaw = player.fps.yaw;
		thrown->bounces = 0;
		transform->transform.set_position( launch.from );
	}

	// すぐ離したときは、長く押すとどうなるかを、落ちる所の光が遠くへ動いていく様子で見せる
	if ( charge >= 0.5f ) { tool.has_held = true; }
	if ( item != ChaseItem::Slingshot && ! tool.has_held && charge < 0.3f ) { tool.hint_timer = ToolComponent::hint_time; tool.hint_item = item; }

	sound_request::play_at_volume( player.entity, item == ChaseItem::Slingshot ? "sling-shot" : item == ChaseItem::Can ? "can-throw" : "throw", 0.4f + 0.6f * charge );
	debug_log( "[追いかけっこ] 投げた（道具 " + std::to_string( static_cast< int >( item ) ) + "・強さ " + std::to_string( static_cast< int >( charge * 100.f ) ) + "%）" );
}

} // namespace blue_sky::ecs
