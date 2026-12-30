#include "EntityObject.h"

#include <blue_sky/ecs/ObjectBody.h>
#include <blue_sky/ecs/Flicker.h>
#include <blue_sky/ecs/component/PhysicsBodyComponent.h>
#include <blue_sky/ecs/component/SimpleObjectComponent.h>
#include <blue_sky/ecs/component/CollisionTraitsComponent.h>
#include <blue_sky/ecs/component/ObjectRenderComponent.h>
#include <blue_sky/ecs/component/AnimationComponent.h>
#include <core/animation/AnimationPlayer.h>

#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/math/Quaternion.h>

#include <common/math.h>

#include <core/physics/RigidBody.h>

#include <cmath>

namespace blue_sky::ecs
{

EntityObject::EntityObject( core::ecs::Entity* entity )
	: entity_( entity )
	, transform_( entity ? entity->get_component< core::ecs::TransformComponent >() : nullptr )
	, body_( entity ? entity->get_component< PhysicsBodyComponent >() : nullptr )
	, state_( entity ? entity->get_component< SimpleObjectComponent >() : nullptr )
{

}

core::physics::RigidBody* EntityObject::get_rigid_body() const
{
	return body_ ? body_->get() : nullptr;
}

void EntityObject::commit_transform()
{
	if ( get_rigid_body() )
	{
		object_body::write_transform( * get_rigid_body(), body_->height_offset, transform_->transform );
	}
}

const core::Vector& EntityObject::get_location() const
{
	return transform_->transform.get_position();
}

void EntityObject::set_location( const core::Vector& location )
{
	transform_->transform.set_position( location );
	commit_transform();
}

const core::Transform& EntityObject::get_transform() const
{
	return transform_->transform;
}

core::Vector EntityObject::get_velocity() const
{
	return get_rigid_body() ? object_body::get_velocity( * get_rigid_body() ) : core::Vector::Zero;
}

void EntityObject::set_velocity( const core::Vector& velocity )
{
	if ( get_rigid_body() )
	{
		object_body::set_velocity( * get_rigid_body(), velocity );
	}
}

void EntityObject::update_velocity_by_target_location( const core::Vector& target_location, float_t speed )
{
	core::Vector relative_position = target_location - get_location();

	if ( relative_position.length() > 0.1f )
	{
		relative_position.normalize();
	}

	set_velocity( relative_position * speed );
}

void EntityObject::stop_at_target_location( const core::Vector& target_location )
{
	set_location( target_location );
	set_velocity( core::Vector::Zero );
}

float_t EntityObject::get_direction_degree() const
{
	return state_ ? state_->direction_degree : 0.f;
}

void EntityObject::set_direction_degree( float_t degree )
{
	while ( degree < 0.f ) degree += 360.f;
	while ( degree > 360.f ) degree -= 360.f;

	if ( state_ )
	{
		state_->direction_degree = degree;
	}

	core::Quaternion q{};
	q.set_yaw_pitch_roll( math::degree_to_radian( degree ), 0.f, 0.f );
	transform_->transform.set_rotation( q );

	commit_transform();
}

void EntityObject::chase_direction_degree( float_t d, float_t speed )
{
	float_t current = get_direction_degree();

	while ( current < 0.f ) current += 360.f;
	while ( current > 360.f ) current -= 360.f;

	while ( d < 0.f ) d += 360.f;
	while ( d > 360.f ) d -= 360.f;

	float_t diff = d - current;

	while ( diff < -180.f ) diff += 360.f;
	while ( diff >  180.f ) diff -= 360.f;

	set_direction_degree( math::chase( current, current + diff, speed ) );
}

void EntityObject::chase_direction_to( const core::Vector& location, float_t speed )
{
	core::Vector relative_position = location - get_location();
	relative_position.set_y( 0 );

	chase_direction_degree( math::radian_to_degree( std::atan2( relative_position.x(), relative_position.z() ) ), speed );
}

core::Vector EntityObject::get_front() const
{
	// 以前の ActiveObject::set_direction_degree と同じ計算（Y 軸の回転行列で前を回して正規化する）
	core::Matrix m;
	m.set_rotation_xyz( 0, math::degree_to_radian( get_direction_degree() ), 0 );

	core::Vector front = core::Vector::Forward * m;
	front.normalize();

	return front;
}

core::Vector EntityObject::get_right() const
{
	core::Matrix m;
	m.set_rotation_xyz( 0, math::degree_to_radian( get_direction_degree() ), 0 );

	core::Vector right = core::Vector::Right * m;
	right.normalize();

	return right;
}

core::Vector EntityObject::get_start_location() const
{
	return state_ ? state_->start_location : get_location();
}

unsigned int EntityObject::get_flicker_seed() const
{
	return static_cast< unsigned int >( entity_->get_id() );
}

float_t EntityObject::get_flicker_phase() const
{
	// 以前は使うたびに乱数を作り直していて（flicker::phase）、1 万個の風船で Release 約 11 ms かかっていた
	if ( ! state_ )
	{
		return flicker::phase( get_flicker_seed() );
	}

	if ( state_->flicker_phase < 0.f )
	{
		state_->flicker_phase = flicker::phase( get_flicker_seed() );
	}

	return state_->flicker_phase;
}

void EntityObject::update_location_by_flicker( const core::Vector& base_location, float_t scale, float_t scene_elapsed_time )
{
	set_location( base_location + core::Vector( 0.f, flicker::height_offset_at_phase( get_flicker_phase(), scene_elapsed_time, scale ), 0.f ) );
}

void EntityObject::update_velocity_by_flicker( const core::Vector& base_location, float_t scale, float_t scene_elapsed_time )
{
	const core::Vector target_location = base_location + core::Vector( 0.f, flicker::height_offset_at_phase( get_flicker_phase(), scene_elapsed_time, scale ), 0.f );
	const core::Vector relative_position = target_location - get_location();
	const core::Vector velocity = get_velocity();

	set_velocity( core::Vector( velocity.x(), relative_position.y(), velocity.z() ) );
}

void EntityObject::set_start_location( const core::Vector& location )
{
	if ( state_ )
	{
		state_->start_location = location;
	}

	// 剛体へは送らない（以前の ActiveObject::set_start_location と同じ。剛体を作る前に呼ぶ・やり直しで送る）
	transform_->transform.set_position( location );
}

void EntityObject::set_start_rotation( float_t x, float_t y, float_t z )
{
	if ( state_ )
	{
		state_->start_rotation.set( x, y, z );
	}

	core::Quaternion q{};
	q.set_yaw_pitch_roll( math::degree_to_radian( y ), math::degree_to_radian( x ), math::degree_to_radian( z ) );
	transform_->transform.set_rotation( q );
}

void EntityObject::set_start_direction_degree( float_t degree )
{
	if ( state_ )
	{
		state_->start_direction_degree = degree;
	}
}

void EntityObject::reset_to_start()
{
	if ( auto* traits = entity_->get_component< CollisionTraitsComponent >() )
	{
		traits->is_dead = false;
	}

	if ( core::physics::RigidBody* body = get_rigid_body() )
	{
		const core::Vector start_location = state_ ? state_->start_location : get_location();
		const core::Vector start_rotation = state_ ? state_->start_rotation : core::Vector::Zero;

		core::Transform& transform = transform_->transform;

		transform.set_position( start_location );
		transform.set_rotation( core::Quaternion::from_yaw_pitch_roll( math::degree_to_radian( start_rotation.y() ), math::degree_to_radian( start_rotation.x() ), math::degree_to_radian( start_rotation.z() ) ) );

		// 以前の ActiveObject::restart と同じ順・同じ値（動きの状態・世界の位置には足元の位置を入れ、最後に向きを変えるときに高さのずれを足して送り直す）
		body->activate( true );
		body->set_motion_state_transform( transform );

		body->set_world_transform( transform );

		body->set_linear_velocity( core::Vector::Zero );
		body->set_interpolation_linear_velocity( core::Vector::Zero );

		body->set_angular_velocity( core::Vector::Zero );
		body->set_interpolation_angular_velocity( core::Vector::Zero );

		body->set_gravity( state_ ? state_->default_gravity : core::Vector::Zero );

		body->clear_forces();

		set_direction_degree( state_ ? state_->start_direction_degree : 0.f );

		// 種類ごとに違う値（以前は派生クラスの restart が持っていた）
		if ( state_ && state_->restart_mass >= 0.f )
		{
			object_body::set_mass( * body, state_->restart_mass );		// 以前の Goal::restart・Switch::restart
		}

		if ( state_ && state_->restart_angular_factor >= 0.f )
		{
			object_body::set_angular_factor( * body, state_->restart_angular_factor );	// 以前の Switch::restart
		}

		if ( state_ && state_->restart_friction >= 0.f )
		{
			object_body::set_friction( * body, state_->restart_friction );	// 以前の Switch::restart
		}
	}

	set_visible( true, true );

	if ( auto* render = entity_->get_component< ObjectRenderComponent >() )
	{
		render->is_hidden = false;
	}
}

void EntityObject::disable()
{
	if ( auto* traits = entity_->get_component< CollisionTraitsComponent >() )
	{
		traits->is_dead = true;
	}

	set_visible( false, false );
}

bool EntityObject::is_dead() const
{
	const auto* traits = entity_->get_component< CollisionTraitsComponent >();

	return traits && traits->is_dead;
}

void EntityObject::play_animation( const char_t* name, bool force, bool loop )
{
	if ( core::animation::AnimationPlayer* player = get_animation_player() )
	{
		player->play( name, force, loop );
	}
}

core::animation::AnimationPlayer* EntityObject::get_animation_player() const
{
	auto* animation = entity_->get_component< AnimationComponent >();

	return animation ? animation->player.get() : nullptr;
}

void EntityObject::set_visible( bool mesh, bool line )
{
	if ( auto* render = entity_->get_component< ObjectRenderComponent >() )
	{
		render->is_mesh_visible = mesh;
		render->is_line_visible = line;
		render->is_visible = mesh || line;
	}
}

} // namespace blue_sky::ecs
