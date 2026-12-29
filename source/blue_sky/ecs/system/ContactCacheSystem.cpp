#include "ContactCacheSystem.h"

#include <GameObject/GameObjectContext.h>

namespace blue_sky::ecs
{

void ContactCacheSystem::update()
{
	const float_t delta_time = context_->get_delta_time();

	for ( auto& i : get_component_list() )
	{
		std::get< ContactCacheComponent* >( i.second )->cache.update( delta_time );
	}
}

} // namespace blue_sky::ecs
