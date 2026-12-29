#include "MoveToTarget.h"

#include <blue_sky/ecs/component/TargetDirectionComponent.h>
#include <blue_sky/ecs/component/TargetLocationComponent.h>
#include <blue_sky/ecs/component/TargetMoverComponent.h>

#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <vector>

namespace blue_sky::ecs::move_to_target
{

bool is_location_reached( float_t distance, float_t speed, float_t delta_time )
{
	return distance < ( std::max )( 0.1f, speed * delta_time );
}

bool set_location( core::ecs::Entity* entity, const core::Vector& location, float_t speed )
{
	if ( ! entity || ! entity->get_component< TargetMoverComponent >() )
	{
		return false;
	}

	auto* target = entity->get_component< TargetLocationComponent >();

	if ( ! target )
	{
		target = entity->add_component< TargetLocationComponent >();
	}

	target->location = location;
	target->speed = speed;

	return true;
}

bool set_direction( core::ecs::Entity* entity, float_t degree, float_t speed )
{
	if ( ! entity || ! entity->get_component< TargetMoverComponent >() )
	{
		return false;
	}

	auto* direction = entity->get_component< TargetDirectionComponent >();

	if ( ! direction )
	{
		direction = entity->add_component< TargetDirectionComponent >();
	}

	direction->is_entity_target = false;
	direction->degree = degree;
	direction->speed = speed;

	return true;
}

bool set_direction_to_entity( core::ecs::Entity* entity, core::ecs::EntityId target_id, float_t speed )
{
	if ( ! entity || ! entity->get_component< TargetMoverComponent >() )
	{
		return false;
	}

	auto* direction = entity->get_component< TargetDirectionComponent >();

	if ( ! direction )
	{
		direction = entity->add_component< TargetDirectionComponent >();
	}

	direction->is_entity_target = true;
	direction->target_entity = target_id;
	direction->speed = speed;

	return true;
}

void clear_all( core::ecs::EntityManager& entity_manager )
{
	// 回している間は部品を外せないので、番号を控えてから外す
	std::vector< core::ecs::EntityId > ids;

	entity_manager.for_each< TargetLocationComponent >( [ & ids ] ( core::ecs::EntityId id, TargetLocationComponent& ) { ids.push_back( id ); } );
	entity_manager.for_each< TargetDirectionComponent >( [ & ids ] ( core::ecs::EntityId id, TargetDirectionComponent& ) { ids.push_back( id ); } );

	for ( const auto id : ids )
	{
		core::ecs::Entity* entity = entity_manager.find( id );

		entity->remove_component< TargetLocationComponent >();
		entity->remove_component< TargetDirectionComponent >();
	}
}

} // namespace blue_sky::ecs::move_to_target
