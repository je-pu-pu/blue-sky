#include "TrailSystem.h"

#include <core/TimeManager.h>

namespace blue_sky::ecs
{

void TrailSystem::update()
{
	const float dt = time_manager_->get_delta_time();

	for ( auto& [ id, tuple ] : get_component_list() )
	{
		auto& trail = * std::get< TrailComponent* >( tuple );
		const auto& item = * std::get< ThrownItemComponent* >( tuple );

		for ( auto& p : trail.points ) { p.age += dt; }
		std::erase_if( trail.points, [] ( const TrailComponent::Point& p ) { return p.age >= TrailComponent::life; } );

		// 跳ね返って転がる間は、跡を付けない（当たった所で筋が終わる）
		const bool is_flying = item.phase == ThrownItemComponent::Phase::Flying;
		if ( is_flying && item.bounces == 0 )
		{
			trail.points.push_back( { std::get< core::ecs::TransformComponent* >( tuple )->transform.get_position(), 0.f, ! trail.is_flying } );
		}
		trail.is_flying = is_flying && item.bounces == 0;
	}
}

} // namespace blue_sky::ecs
