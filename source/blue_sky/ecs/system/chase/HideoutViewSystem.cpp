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
	bool is_inside = player.hiding.phase != HidingComponent::Phase::None && ! game.run.is_replaying && game.stage.hideouts[ player.hiding.hideout ].rect.contains( eye.x(), eye.z() );

	const std::size_t interior = is_inside ? game.stage.hideout_interiors[ player.hiding.hideout ] : 0;
	if ( interior == ChaseStageComponent::no_interior ) { is_inside = false; }    // 外の形のまま中に入る

	core::math::Vector center;
	if ( is_inside )
	{
		const auto& h = game.stage.hideouts[ player.hiding.hideout ];
		center = core::math::Vector( ( h.rect.min_x + h.rect.max_x ) * 0.5f, h.floor, ( h.rect.min_z + h.rect.max_z ) * 0.5f );
	}

	for ( auto& [ id, tuple ] : get_component_list() )
	{
		const auto& part = * std::get< HideoutPartComponent* >( tuple );
		auto* transform = std::get< core::ecs::TransformComponent* >( tuple );
		const std::size_t current = part.is_interior ? interior : player.hiding.hideout;
		const bool is_shown = ( is_inside && part.hideout == current ) == part.is_interior;
		if ( part.is_interior ) { transform->transform.set_position( is_shown ? center + part.offset : core::math::Vector( 0.f, -1000.f, 0.f ) ); }
		transform->scale = is_shown ? part.scale : core::math::Vector( 0.0001f, 0.0001f, 0.0001f );
	}
}

} // namespace blue_sky::ecs
