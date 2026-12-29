#include "HideoutViewSystem.h"

#include <core/ecs/EntityManager.h>

namespace blue_sky::ecs
{

void HideoutViewSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	const auto& game = * found;
	const auto& player = game.player;

	const auto eye = player.get_eye();
	const bool is_inside = player.hiding.phase != HidingComponent::Phase::None && ! game.run.is_replaying && game.stage.hideouts[ player.hiding.hideout ].rect.contains( eye.x(), eye.z() );

	for ( auto& [ id, tuple ] : get_component_list() )
	{
		const auto& part = * std::get< HideoutPartComponent* >( tuple );
		const bool is_shown = ( is_inside && part.hideout == player.hiding.hideout ) == part.is_interior;
		std::get< core::ecs::TransformComponent* >( tuple )->scale = is_shown ? part.scale : core::math::Vector( 0.0001f, 0.0001f, 0.0001f );
	}
}

} // namespace blue_sky::ecs
