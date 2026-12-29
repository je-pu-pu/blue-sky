#include "SoundRequest.h"

#include <blue_sky/ecs/component/SoundComponent.h>

#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>

namespace blue_sky::ecs::sound_request
{

namespace
{

void add( core::ecs::Entity* entity, const SoundComponent::Request& request )
{
	if ( auto* sound = entity ? entity->get_component< SoundComponent >() : nullptr )
	{
		sound->requests.push_back( request );
	}
}

} // namespace

void play( core::ecs::Entity* entity, const char_t* name, bool loop, bool force )
{
	add( entity, { SoundComponent::Action::PLAY, name, loop, force } );
}

void stop( core::ecs::Entity* entity, const char_t* name )
{
	add( entity, { SoundComponent::Action::STOP, name } );
}

void fade_out( core::ecs::Entity* entity, const char_t* name )
{
	add( entity, { SoundComponent::Action::FADE_OUT, name } );
}

void clear_all( core::ecs::EntityManager& entity_manager )
{
	entity_manager.for_each< SoundComponent >( [] ( core::ecs::EntityId, SoundComponent& c ) { c.requests.clear(); } );
}

} // namespace blue_sky::ecs::sound_request
