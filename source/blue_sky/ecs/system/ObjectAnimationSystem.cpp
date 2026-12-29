#include "ObjectAnimationSystem.h"

#include <core/animation/AnimationPlayer.h>

namespace blue_sky::ecs
{

void ObjectAnimationSystem::update()
{
	for ( auto& i : get_component_list() )
	{
		const auto* animation = std::get< AnimationComponent* >( i.second );

		if ( animation->player )
		{
			animation->player->update();
		}
	}
}

} // namespace blue_sky::ecs
