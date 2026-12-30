#include "SoundSystem.h"

#include <GameObject/GameObjectContext.h>

#include <blue_sky/ecs/EntityObject.h>

#include <core/ecs/EntityManager.h>
#include <core/sound/Sound.h>
#include <core/sound/SoundManager.h>

#include <algorithm>

namespace blue_sky::ecs
{

namespace
{

void process( core::sound::Sound& sound, const SoundComponent::Request& request, core::ecs::Entity* entity )
{
	switch ( request.action )
	{
	case SoundComponent::Action::PLAY:
		if ( request.force || ! sound.is_playing() )
		{
			const EntityObject object( entity );

			if ( request.position )
			{
				sound.set_3d_position( request.position->x(), request.position->y(), request.position->z() );
			}

			// 位置の無い物体なら、音の位置は変えない
			else if ( object.is_valid() )
			{
				// 以前の GameObject::play_sound と同じ値を渡す（速度の 2 つ目に z を渡しているのも以前のまま）
				const core::Vector location = object.get_location();
				const core::Vector velocity = object.get_velocity();

				sound.set_3d_position( location.x(), location.y(), location.z() );
				sound.set_3d_velocity( velocity.x(), velocity.z(), velocity.z() );
			}

			if ( request.volume )
			{
				sound.set_volume( * request.volume );
			}

			sound.set_muffle( 0.f );    // こもりは、この後で当て直す
			sound.play( request.loop );
		}
		break;

	case SoundComponent::Action::MOVE:
		if ( request.position )
		{
			sound.set_3d_position( request.position->x(), request.position->y(), request.position->z() );
		}
		if ( request.volume )
		{
			sound.set_volume( * request.volume );
		}
		break;

	case SoundComponent::Action::STOP:
		sound.stop();
		break;

	case SoundComponent::Action::FADE_OUT:
		sound.fade_out();
		break;
	}
}

} // namespace

void SoundSystem::update()
{
	id_list_.clear();

	for ( const auto& i : get_component_list() )
	{
		const auto* component = std::get< SoundComponent* >( i.second );
		if ( ! component->requests.empty() || ! component->muffles.empty() )
		{
			id_list_.push_back( i.first );
		}
	}

	std::sort( id_list_.begin(), id_list_.end() );

	for ( const core::ecs::EntityId id : id_list_ )
	{
		core::ecs::Entity* entity = get_entity_manager()->find( id );
		auto& component = * entity->get_component< SoundComponent >();
		auto& requests = component.requests;

		for ( const auto& request : requests )
		{
			if ( core::sound::Sound* sound = context_->sound_manager ? context_->sound_manager->get_sound( request.name.c_str() ) : nullptr )
			{
				process( * sound, request, entity );
			}
		}

		requests.clear();

		std::erase_if( component.muffles, [&] ( const SoundComponent::Muffle& muffle )
		{
			core::sound::Sound* sound = context_->sound_manager ? context_->sound_manager->get_sound( muffle.name.c_str() ) : nullptr;
			if ( ! sound || ! sound->is_playing() ) { return true; }
			sound->set_muffle( muffle.amount );
			return false;
		} );
	}
}

} // namespace blue_sky::ecs
