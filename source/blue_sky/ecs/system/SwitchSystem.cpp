#include "SwitchSystem.h"


#include <blue_sky/ecs/EntityObject.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/component/StageActionComponent.h>

#include <core/ecs/EntityManager.h>

#include <algorithm>

namespace blue_sky::ecs
{

void SwitchSystem::update()
{
	id_list_.clear();

	for ( const auto& i : get_component_list() )
	{
		if ( ! std::get< SwitchComponent* >( i.second )->requests.empty() )
		{
			id_list_.push_back( i.first );
		}
	}

	std::sort( id_list_.begin(), id_list_.end() );

	for ( const EntityId id : id_list_ )
	{
		core::ecs::Entity* entity = get_entity_manager()->find( id );
		auto& requests = entity->get_component< SwitchComponent >()->requests;

		for ( const Request request : requests )
		{
			process( * entity, request );
		}

		requests.clear();
	}
}

void SwitchSystem::process( core::ecs::Entity& entity, Request request )
{
	auto* s = entity.get_component< SwitchComponent >();

	switch ( request )
	{
	case Request::TOGGLE:
		if ( s->state == State::ON && turn_off( entity ) )
		{
			request_stage_actions( entity, "turn-off" );
		}
		else if ( s->state == State::OFF && turn_on( entity ) )
		{
			request_stage_actions( entity, "turn-on" );
		}
		break;

	case Request::TURN_ON:
		turn_on( entity );
		break;

	case Request::TURN_OFF:
		turn_off( entity );
		break;

	case Request::BREAK:
		if ( s->state != State::BROKEN )
		{
			s->state = State::BROKEN;
			play_feedback( entity, "OnOff", true, nullptr );
		}
		break;
	}
}

bool SwitchSystem::turn_on( core::ecs::Entity& entity )
{
	auto* s = entity.get_component< SwitchComponent >();

	if ( s->state == State::ON )
	{
		return false;
	}

	s->state = State::ON;

	play_feedback( entity, "TurnOn", false, "switch-on" );

	return true;
}

bool SwitchSystem::turn_off( core::ecs::Entity& entity )
{
	auto* s = entity.get_component< SwitchComponent >();

	if ( s->state == State::OFF )
	{
		return false;
	}

	s->state = State::OFF;

	play_feedback( entity, "TurnOff", false, "switch-off" );

	return true;
}

void SwitchSystem::play_feedback( core::ecs::Entity& entity, const char_t* animation, bool loop, const char_t* sound )
{
	if ( ! entity.get_component< SwitchComponent >()->has_feedback )
	{
		return;
	}

	EntityObject object( & entity );

	object.play_animation( animation, false, loop );		// アニメーションを持たないモデルなら何もしない

	if ( sound )
	{
		sound_request::play( object.get_entity(), sound );
	}
}

void SwitchSystem::request_stage_actions( core::ecs::Entity& entity, const char_t* event )
{
	auto* stage_action = entity.get_component< StageActionComponent >();

	if ( ! stage_action )
	{
		return;
	}

	for ( const auto& handler : stage_action->handlers )
	{
		if ( handler.event == event )
		{
			stage_action->requests.push_back( handler.action );
		}
	}
}

} // namespace blue_sky::ecs
