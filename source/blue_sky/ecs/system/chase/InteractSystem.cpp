#include "InteractSystem.h"

#include <Scene/ChaseRun.h>
#include <blue_sky/DebugLog.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/component/chase/NoisePropComponent.h>
#include <blue_sky/ecs/component/chase/RideComponent.h>
#include <blue_sky/ecs/component/chase/StoneComponent.h>

#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void InteractSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;
	auto& enemies = game.enemies;

	carry( game );
	if ( ! player.input.interact ) { return; }

	switch ( player.focus.kind )
	{
	case FocusComponent::Kind::Item:        steal( game ); break;
	case FocusComponent::Kind::Hideout:     chase::begin_hiding( game, player.focus.hideout ); break;
	case FocusComponent::Kind::Can:         pick_can( game ); break;
	case FocusComponent::Kind::Stone:       pick_stone( game ); break;
	case FocusComponent::Kind::Zipline:     grab_zipline( game ); break;
	case FocusComponent::Kind::Leave:       leave_hideout( game ); break;
	case FocusComponent::Kind::Drop:        player.tool.carried.reset(); break;
	case FocusComponent::Kind::DownedEnemy: player.tool.carried = static_cast< core::ecs::EntityId >( enemies[ player.focus.enemy ].entity->get_id() ); break;
	case FocusComponent::Kind::EnemyBack:   press_switch( enemies[ player.focus.enemy ] ); break;
	default: break;
	}
}

void InteractSystem::carry( chase::Game& game ) const
{
	auto& player = game.player;

	auto* transform = player.tool.carried ? chase::find_transform( game, * player.tool.carried ) : nullptr;
	if ( ! transform ) { return; }

	const Vector forward( std::sin( player.fps.yaw ), 0.f, std::cos( player.fps.yaw ) );
	Vector p = player.get_position() + forward * 1.2f;
	p.set_y( 0.3f );    // 引きずる高さ
	transform->transform.set_position( p );
}

void InteractSystem::steal( chase::Game& game ) const
{
	auto& run = game.run;
	auto& player = game.player;

	run.has_item = true;
	run.escaped_timer = 0.f;
	player.fps.sprint_multiplier = chase_run::loaded_speed / chase_run::walk_speed;    // 品物が重いので、走るのが少し遅くなる
	run.steal_timer = 0.25f;

	sound_request::play( player.entity, "pickup" );
	debug_log( run.is_alarm_raised ? "[追いかけっこ] 品物を盗んだ（警報の後）" : "[追いかけっこ] 品物を静かに盗んだ" );
}

void InteractSystem::pick_can( chase::Game& game ) const
{
	auto& tool = game.player.tool;
	const auto id = game.stage.cans[ game.player.focus.can ];
	auto* entity = game.entity_manager.find( id );
	if ( ! entity ) { return; }

	auto* can = entity->get_component< NoisePropComponent >();
	can->is_held = true;
	can->is_moving = false;
	can->noise_timer = 0.f;
	can->velocity = Vector( 0.f, 0.f, 0.f );
	tool.held_can = id;
	tool.selected = ChaseItem::Can;    // すぐに投げられるよう、手に持つ
	tool.switch_timer = 0.15f;
	sound_request::play( game.player.entity, "can-pick" );
}

void InteractSystem::pick_stone( chase::Game& game ) const
{
	auto& tool = game.player.tool;
	auto* entity = game.entity_manager.find( game.stage.stones[ game.player.focus.stone ] );
	auto* stone = entity ? entity->get_component< StoneComponent >() : nullptr;
	if ( ! stone || stone->is_taken || tool.stone_count >= ToolComponent::stone_max ) { return; }

	const Vector underground( 0.f, -1000.f, 0.f );
	stone->is_taken = true;
	entity->get_component< core::ecs::TransformComponent >()->transform.set_position( underground );
	for ( const auto id : stone->extras ) { if ( auto* t = chase::find_transform( game, id ) ) { t->transform.set_position( underground ); } }

	tool.stone_count = ( std::min )( ToolComponent::stone_max, tool.stone_count + StoneComponent::count );
	tool.selected = ChaseItem::Slingshot;    // すぐに撃てるよう、パチンコに持ち替える
	tool.switch_timer = 0.15f;
	sound_request::play( game.player.entity, "stone-pick" );
}

void InteractSystem::grab_zipline( chase::Game& game ) const
{
	auto& player = game.player;
	auto* ride = player.entity->get_component< RideComponent >();
	if ( ! ride ) { return; }

	ride->line = player.focus.zipline;
	ride->along = 0.f;
	ride->speed = 1.5f;
	sound_request::play( player.entity, "zipline-grab" );
	debug_log( "[追いかけっこ] 滑車につかまった" );
}

void InteractSystem::press_switch( chase::Enemy& enemy ) const
{
	sound_request::play_at( enemy.entity, "switch", enemy.transform.transform.get_position() + Vector( 0.f, 1.f, 0.f ) );
	chase::neutralize( enemy );
}

void InteractSystem::leave_hideout( chase::Game& game ) const
{
	auto& stage = game.stage;
	auto& player = game.player;

	player.hiding.phase = HidingComponent::Phase::Leaving;
	player.hiding.timer = 0.3f;
	chase::begin_view_move( player, player.hiding.timer );
	sound_request::play( player.entity, stage.hideouts[ player.hiding.hideout ].is_soft ? "hide-boxes" : "hide-locker" );
}

} // namespace blue_sky::ecs
