#pragma once

#include <blue_sky/ecs/component/chase/ThrownItemComponent.h>
#include <blue_sky/ecs/component/chase/TrailComponent.h>

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/// 飛んでいる物の跡を残し、時間がたつと薄れさせる
class TrailSystem : public core::ecs::System< TrailComponent, ThrownItemComponent, core::ecs::TransformComponent >
{
public:
	explicit TrailSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	const core::TimeManager* time_manager_;

}; // class TrailSystem

} // namespace blue_sky::ecs
