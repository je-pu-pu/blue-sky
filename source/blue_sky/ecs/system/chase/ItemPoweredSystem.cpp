#include "ItemPoweredSystem.h"

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>

namespace blue_sky::ecs
{

void ItemPoweredSystem::update()
{
	const auto game = chase::find_game( * get_entity_manager() );
	if ( ! game ) { return; }

	const float step = time_manager_->get_delta_time() / ItemPoweredComponent::fade_time;

	for ( auto& [ id, tuple ] : get_component_list() )
	{
		auto& lamp = * std::get< ItemPoweredComponent* >( tuple );
		lamp.level = std::clamp( lamp.level + ( game->run.has_item ? -step : step ), 0.f, 1.f );
		std::get< HaloComponent* >( tuple )->power = lamp.power * lamp.level;
	}
}

} // namespace blue_sky::ecs
