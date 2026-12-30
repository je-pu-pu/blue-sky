#include "PlayerObject.h"

#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/GameObjectRef.h>
#include <blue_sky/ecs/ObjectBody.h>
#include <blue_sky/ecs/PlayerInventoryObject.h>
#include <blue_sky/ecs/component/CollisionTraitsComponent.h>

#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/RigidBody.h>

#include <common/math.h>

#include <algorithm>
#include <string>

namespace blue_sky::ecs
{

using core::Vector;
using ActionMode = PlayerBehaviorComponent::ActionMode;
using ItemType = PlayerBehaviorComponent::ItemType;

PlayerObject::PlayerObject( core::ecs::Entity* e )
	: entity( e )
	, behavior( e ? e->get_component< PlayerBehaviorComponent >() : nullptr )
	, inventory( e ? e->get_component< PlayerInventoryComponent >() : nullptr )
	, object( e )
	, body( behavior ? object.get_rigid_body() : nullptr )
{

}

void PlayerObject::play_sound( const char_t* name, bool loop, bool force ) const
{
	sound_request::play( object.get_entity(), name, loop, force );
}

void PlayerObject::stop_sound( const char_t* name ) const
{
	sound_request::stop( object.get_entity(), name );
}

void PlayerObject::fade_out_sound( const char_t* name ) const
{
	sound_request::fade_out( object.get_entity(), name );
}

void PlayerObject::restart()
{
	if ( ! is_valid() )
	{
		return;
	}

	PlayerBehaviorComponent& p = * behavior;

	if ( body )
	{
		object_body::set_angular_factor( * body, 0.f );
		object_body::set_friction( * body, 0.f );
		object_body::set_mass( * body, PlayerBehaviorComponent::PlayerMass );
	}

	p.is_on_footing = false;
	p.is_jumping = false;
	p.is_jumpable = false;
	p.is_clambering = false;
	p.is_located_on_die = false;
	p.is_located_on_safe = false;
	p.is_on_ladder = false;
	p.is_facing_to_block = false;
	p.can_clamber = false;
	p.can_peer_down = false;
	p.can_throw = false;

	p.is_flickering = false;

	p.step_count = 0;
	p.step_speed = PlayerBehaviorComponent::MaxWalkStepSpeed;

	set_action_mode( ActionMode::NONE );

	p.is_action_pre_finish = false;
	p.balloon_sequence_count = 0;

	p.pitch = 0.f;

	p.eye_height = PlayerBehaviorComponent::DefaultEyeHeight;
	p.eye_depth = 0.f;

	// 持ち物は PlayerInventoryObject::restart が戻す（object_rules::restart が呼ぶ）

	p.balloon.reset();

	p.hp = 1;

	p.last_footing_height = location().y();
}

void PlayerObject::set_action_mode( ActionMode action_mode )
{
	PlayerBehaviorComponent& p = * behavior;

	if ( action_mode == p.action_mode )
	{
		return;
	}

	p.action_mode = action_mode;
	p.action_timer = 0.f;

	stop_sound( "fall" );
}

void PlayerObject::finish_rocketing()
{
	stop_sound( "rocket" );
	play_sound( "rocket-burst" );
	set_action_mode( ActionMode::NONE );
	behavior->is_jumping = true;
	behavior->is_action_pre_finish = false;
}

void PlayerObject::set_eye_depth( float_t d )
{
	if ( ! behavior->is_on_footing )
	{
		return;
	}

	if ( location().y() < PlayerBehaviorComponent::MinHeightForPeer )
	{
		return;
	}

	behavior->eye_depth = math::clamp( d, 0.f, 1.f );
}

/// 移動速度を更新する
void PlayerObject::update_step_speed()
{
	PlayerBehaviorComponent& p = * behavior;

	if ( p.action_mode == ActionMode::BALLOON )
	{
		p.step_speed = math::chase( p.step_speed, PlayerBehaviorComponent::MaxWalkStepSpeed, PlayerBehaviorComponent::StepSpeedChaseRate );
	}
	else if ( p.step_count <= 0 )
	{
		// stop
		p.step_speed *= PlayerBehaviorComponent::StepSpeedStopDecay;
	}
	else if ( p.step_count <= PlayerBehaviorComponent::StepCountToRun || ! can_running() )
	{
		// slow walk
		p.step_speed = math::chase( p.step_speed, PlayerBehaviorComponent::MaxWalkStepSpeed, PlayerBehaviorComponent::StepSpeedChaseRate );
	}
	else
	{
		// run
		p.step_speed = math::chase( p.step_speed, PlayerBehaviorComponent::MaxRunStepSpeed, PlayerBehaviorComponent::RunSpeedChaseRate );
	}

	if ( ! p.is_on_footing )
	{
		stop_sound( "walk" );
		stop_sound( "run" );
	}
	else if ( p.is_running() )
	{
		stop_sound( "walk" );
		play_sound( "run", true, false );
	}
	else if ( p.is_walking() )
	{
		stop_sound( "run" );
		play_sound( "walk", true, false );
	}
	else
	{
		stop_sound( "walk" );
		stop_sound( "run" );
	}

	if ( p.step_speed >= PlayerBehaviorComponent::MaxRunStepSpeed && ! p.is_jumping && ! is_falling() )
	{
		play_sound( "short-breath", true, false );
	}
	else
	{
		fade_out_sound( "short-breath" );
	}
}

/// 走ることができるかを調べる
bool PlayerObject::can_running() const
{
	const int stones = inventory ? inventory->get_item_count( ItemType::STONE ) : 0;

	return velocity().length() > PlayerBehaviorComponent::MinVelocityForRun && stones < PlayerBehaviorComponent::MaxStonesForRunning;
}

bool PlayerObject::is_falling() const
{
	return body && body->get_linear_velocity().y() < PlayerBehaviorComponent::FallingVelocityThreshold;
}

void PlayerObject::step( float_t s )
{
	if ( ! is_valid() || ! body )
	{
		return;
	}

	PlayerBehaviorComponent& p = * behavior;

	if ( p.is_uncontrollable() || p.is_rocketing() )
	{
		return;
	}

	p.step_count++;
	update_step_speed();

	const Vector v = front() * s;
	object.set_velocity( velocity() + Vector( v.x() * p.step_speed, 0.f, v.z() * p.step_speed ) );
}

void PlayerObject::side_step( float_t s )
{
	if ( ! is_valid() || ! body )
	{
		return;
	}

	PlayerBehaviorComponent& p = * behavior;

	if ( p.is_uncontrollable() || p.is_rocketing() )
	{
		return;
	}

	const Vector v = right() * s;
	object.set_velocity( velocity() + Vector( v.x() * PlayerBehaviorComponent::SideStepSpeed, 0.f, v.z() * PlayerBehaviorComponent::SideStepSpeed ) );
}

void PlayerObject::ladder_step( float_t s )
{
	if ( ! is_valid() || ! body )
	{
		return;
	}

	PlayerBehaviorComponent& p = * behavior;

	if ( p.is_uncontrollable() || p.is_jumping )
	{
		return;
	}

	Vector v = velocity() + Vector( 0.f, p.pitch * s, 0.f );
	v.set_y( math::clamp( v.y(), -PlayerBehaviorComponent::LadderStepSpeed, PlayerBehaviorComponent::LadderStepSpeed ) );

	object.set_velocity( v );

	play_sound( "ladder-step", true, false );
}

void PlayerObject::stop()
{
	if ( ! is_valid() || ! body )
	{
		return;
	}

	behavior->step_count = 0;
	update_step_speed();
}

void PlayerObject::stop_ladder_step()
{
	stop_sound( "ladder-step" );
}

void PlayerObject::jump()
{
	if ( ! is_valid() || ! body )
	{
		return;
	}

	PlayerBehaviorComponent& p = * behavior;

	if ( ! p.is_jumpable )
	{
		return;
	}

	if ( p.is_on_ladder )
	{
		object.set_velocity( velocity() + Vector( 0.f, PlayerBehaviorComponent::JumpVelocity, 0.f ) + front() * PlayerBehaviorComponent::JumpVelocity );
	}
	else
	{
		object.set_velocity( velocity() + Vector( 0.f, PlayerBehaviorComponent::JumpVelocity, 0.f ) );
	}

	p.is_jumping = true;

	set_action_mode( ActionMode::NONE );

	stop_sound( "short-breath" );

	if ( p.is_running() )
	{
		play_sound( "short-breath-jump" );
	}
	else
	{
		play_sound( "jump" );
	}
}

void PlayerObject::clamber()
{
	if ( ! is_valid() || ! body )
	{
		return;
	}

	PlayerBehaviorComponent& p = * behavior;

	if ( p.can_clamber )
	{
		object.set_velocity( Vector( 0.f, PlayerBehaviorComponent::ClamberVelocity, 0.f ) + front() * PlayerBehaviorComponent::ClamberVelocity );

		if ( ! p.is_clambering )
		{
			p.is_clambering = true;

			play_sound( "clamber", false, false );
		}
	}
	else
	{
		p.is_clambering = false;
	}
}

void PlayerObject::stop_clamber()
{
	if ( auto* p = behavior )
	{
		p->is_clambering = false;
	}
}

void PlayerObject::add_direction_degree( float_t d )
{
	if ( ! is_valid() )
	{
		return;
	}

	set_direction_degree( object.get_direction_degree() + d );
}

void PlayerObject::set_direction_degree( float_t d, bool force )
{
	if ( ! is_valid() )
	{
		return;
	}

	if ( ! force && behavior->is_rocketing() )
	{
		return;
	}

	object.set_direction_degree( d );
}

void PlayerObject::set_pitch( float_t pitch )
{
	if ( auto* p = behavior )
	{
		p->pitch = pitch;
	}
}

void PlayerObject::add_eye_depth( float_t d )
{
	if ( ! is_valid() )
	{
		return;
	}

	if ( d > 0.f && ! behavior->can_peer_down )
	{
		return;
	}

	set_eye_depth( behavior->eye_depth + d );
}

void PlayerObject::rocket( const Vector& direction )
{
	if ( ! is_valid() || ! body )
	{
		return;
	}

	PlayerBehaviorComponent& p = * behavior;

	if ( ! inventory || inventory->get_item_count( ItemType::ROCKET ) <= 0 )
	{
		return;
	}

	p.is_jumping = true;
	p.action_timer = 0.f;

	set_action_mode( ActionMode::ROCKET );
	p.action_base_position = location();

	object.set_velocity( direction * PlayerBehaviorComponent::RocketInitialVelocity );

	PlayerInventoryObject( entity ).use_rocket();

	play_sound( "rocket" );
}

void PlayerObject::throw_stone( const Vector& direction )
{
	if ( ! is_valid() )
	{
		return;
	}

	PlayerBehaviorComponent& p = * behavior;

	if ( ! inventory || inventory->get_item_count( ItemType::STONE ) <= 0 )
	{
		return;
	}

	if ( ! p.can_throw )
	{
		return;
	}

	const std::optional< GameObjectRef > used = PlayerInventoryObject( entity ).use_stone();

	if ( ! used )
	{
		return;
	}

	GameObjectRef stone = * used;

	stone.restart();
	stone.set_location( location() + ( front() * PlayerBehaviorComponent::CollisionDepth ) + Vector( 0.f, p.eye_height, 0.f ) );
	stone.set_velocity( direction * PlayerBehaviorComponent::StoneThrowSpeed );

	play_sound( "stone-throw" );
}

/// 望遠鏡モードを切り替える
void PlayerObject::switch_scope_mode()
{
	if ( ! is_valid() )
	{
		return;
	}

	PlayerBehaviorComponent& p = * behavior;

	if ( p.action_mode == ActionMode::SCOPE )
	{
		set_action_mode( ActionMode::NONE );

		if ( inventory )
		{
			inventory->selected_item_type = ItemType::NONE;
		}
	}
	else
	{
		p.action_mode = ActionMode::SCOPE;		// 以前と同じく、経過時間は戻さず落ちる音も止めない
	}
}

void PlayerObject::start_flickering()
{
	if ( ! is_valid() )
	{
		return;
	}

	behavior->is_flickering = true;
	behavior->action_base_position = location();
}

void PlayerObject::kill()
{
	if ( object.is_dead() )
	{
		return;
	}

	// 以前の ActiveObject::kill（当たりを起こさず、描かない）。object_rules::kill はプレイヤーならここへ来るので呼ばない
	if ( auto* traits = entity->get_component< CollisionTraitsComponent >() )
	{
		traits->is_dead = true;
	}

	object.set_visible( false, false );

	stop_sound( "fall" );
	stop_sound( "walk" );
	stop_sound( "run" );
	play_sound( "dead" );

	if ( body )
	{
		body->set_activation_state_active();
		object_body::set_angular_factor( * body, 1.f );
		object_body::set_friction( * body, 1.f );
	}
}

bool PlayerObject::on_touch_balloon( core::ecs::EntityId balloon )
{
	if ( ! is_valid() )
	{
		return false;
	}

	PlayerBehaviorComponent& p = * behavior;

	if ( p.is_flickering )
	{
		return false;
	}

	p.balloon = balloon;

	p.is_jumping = false;

	set_action_mode( ActionMode::BALLOON );
	p.action_base_position = location();

	p.last_footing_height = location().y();

	p.is_flickering = false;

	p.balloon_sequence_count += 1;
	play_balloon_sound();

	return true;
}

/// 風船をつかんだ音（ステージの設定で、同じ音か、続けてつかんだ数の音階）
void PlayerObject::play_balloon_sound() const
{
	using Type = PlayerBehaviorComponent::BalloonSoundType;

	const Type type = behavior->balloon_sound_type;

	if ( type == Type::MIX || type == Type::SOLO )
	{
		play_sound( "balloon" );
	}
	else if ( type == Type::SCALE )
	{
		constexpr int_t ScaleSoundCount = 7;	// balloon-1 〜 balloon-7
		const int_t playing = std::min( behavior->balloon_sequence_count, ScaleSoundCount );

		for ( int_t n = 1; n <= ScaleSoundCount; n++ )
		{
			const string_t name = "balloon-" + std::to_string( n );

			if ( n == playing )
			{
				play_sound( name.c_str() );
			}
			else
			{
				stop_sound( name.c_str() );
			}
		}
	}
}

bool PlayerObject::on_touch_robot( bool is_chasing )
{
	if ( ! is_valid() )
	{
		return false;
	}

	if ( ! is_chasing )
	{
		return true;
	}

	PlayerBehaviorComponent& p = * behavior;

	if ( ! p.is_uncontrollable() )
	{
		p.hp--;
	}

	if ( p.hp <= 0 )
	{
		kill();

		return true;
	}

	// 押し返される（以前の Player::damage）
	Vector v = -front() * PlayerBehaviorComponent::KnockbackSpeed;
	v.set_y( PlayerBehaviorComponent::KnockbackYVelocity );

	p.uncontrollable_timer = PlayerBehaviorComponent::UncontrollableDuration;

	object.set_velocity( v );

	p.is_jumping = true;

	play_sound( "damage-1" );

	return true;
}

bool PlayerObject::on_touch_ladder()
{
	if ( ! is_valid() )
	{
		return false;
	}

	PlayerBehaviorComponent& p = * behavior;

	p.is_on_ladder = true;

	if ( p.is_rocketing() )
	{
		finish_rocketing();
	}

	p.last_footing_height = location().y();

	return true;
}

void PlayerObject::on_touch_static_object()
{
	if ( is_valid() && behavior->is_rocketing() )
	{
		finish_rocketing();
	}
}

bool PlayerObject::is_falling_to_die() const
{
	if ( ! is_valid() )
	{
		return false;
	}

	const PlayerBehaviorComponent& p = * behavior;

	return is_falling() && ! p.is_on_ladder && ! p.is_rocketing() && p.is_located_on_die;
}

bool PlayerObject::is_dead() const
{
	return is_valid() && object.is_dead();
}

Vector PlayerObject::get_balloon_hold_location() const
{
	if ( ! object.is_valid() )
	{
		return Vector::Zero;
	}

	return object.get_location() + object.get_front() * 0.5f - object.get_right() * 0.25f + Vector( 0, 1.75f, 0 );
}

} // namespace blue_sky::ecs
