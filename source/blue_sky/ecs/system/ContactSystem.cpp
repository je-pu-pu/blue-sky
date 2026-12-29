#include "ContactSystem.h"

#include <GameObject/GameObjectContext.h>

#include <blue_sky/ecs/ContactRules.h>
#include <blue_sky/ecs/EntityObject.h>

#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

namespace blue_sky::ecs
{

namespace
{

/// 当たった 2 つに決まりを当てる（どちらかが消えていれば何もしない）
void apply_contact_rules( core::ecs::EntityManager& entity_manager, core::ecs::EntityId a, core::ecs::EntityId b )
{
	core::ecs::Entity* e0 = entity_manager.find( a );
	core::ecs::Entity* e1 = entity_manager.find( b );

	if ( e0 && e1 )
	{
		contact_rules::on_collide( * e0, * e1 );
	}
}

} // namespace

void PlayerContactSystem::update()
{
	if ( ! context_->physics )
	{
		return;
	}

	ContactEventList events( get_entity_manager() );

	for ( const auto& i : get_component_list() )
	{
		if ( const core::physics::RigidBody* body = EntityObject( get_entity_manager()->find( i.first ) ).get_rigid_body() )
		{
			context_->physics->contact_test( * body, [ & events ] ( std::optional< core::ecs::EntityId > a, std::optional< core::ecs::EntityId > b ) { events.add_contact( a, b ); } );
		}
	}

	// 決まりを当てるのは一覧を回し終えてから（当たった先で物体が増減しても壊れないように）
	events.dispatch( * this );
}

void PlayerContactSystem::on_collide( core::ecs::EntityId a, core::ecs::EntityId b )
{
	apply_contact_rules( * get_entity_manager(), a, b );
}

void ContactSystem::update()
{
	if ( ! context_->physics )
	{
		return;
	}

	ContactEventList events( get_entity_manager() );

	// めり込んでいる接点 1 つにつき 1 組
	context_->physics->for_each_penetrating_contact( [ & events ] ( std::optional< core::ecs::EntityId > a, std::optional< core::ecs::EntityId > b ) { events.add_contact( a, b ); } );
	events.dispatch( * this );
}

void ContactSystem::on_collide( core::ecs::EntityId a, core::ecs::EntityId b )
{
	apply_contact_rules( * get_entity_manager(), a, b );
}

} // namespace blue_sky::ecs
