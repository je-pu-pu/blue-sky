#include "CollisionQuery.h"

#include <core/ecs/EntityManager.h>

namespace blue_sky::ecs::collision
{

const CollisionTraitsComponent* find_traits( const core::ecs::EntityManager* entity_manager, std::optional< core::ecs::EntityId > id )
{
	if ( ! id || ! entity_manager )
	{
		return nullptr;
	}

	const core::ecs::Entity* entity = entity_manager->find( * id );

	return entity ? entity->get_component< CollisionTraitsComponent >() : nullptr;
}

bool is_vanished( const core::ecs::EntityManager* entity_manager, std::optional< core::ecs::EntityId > id )
{
	if ( ! id )
	{
		return false;
	}

	return ! entity_manager || ! entity_manager->is_alive( * id );
}

bool is_ray_target( const core::ecs::EntityManager* entity_manager, std::optional< core::ecs::EntityId > tag, bool include_soft_footing )
{
	// 以前の ClosestNotMe::addSingleResult と同じ順・同じ決まり（自分は PhysicsManager::ray_test_closest が除く）
	if ( is_vanished( entity_manager, tag ) )
	{
		return false;
	}

	if ( const auto* traits = find_traits( entity_manager, tag ) )
	{
		if ( traits->is_dead || traits->is_ghost )
		{
			return false;
		}

		if ( ! include_soft_footing && ! traits->is_hard )
		{
			return false;
		}
	}

	return true;
}

bool is_block( const core::ecs::EntityManager* entity_manager, std::optional< core::ecs::EntityId > tag )
{
	// 以前の WithoutMeContactResultCallback::is_ignored の逆（自分は PhysicsManager::box_contact_test が除く）
	if ( is_vanished( entity_manager, tag ) )
	{
		return false;
	}

	const auto* traits = find_traits( entity_manager, tag );

	return ! traits || traits->is_block;
}

} // namespace blue_sky::ecs::collision
