#pragma once

#include <blue_sky/ecs/component/chase/DebrisComponent.h>

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/// 飛び散ったかけらを動かし、床で止める
class DebrisSystem : public core::ecs::System< DebrisComponent, core::ecs::TransformComponent >
{
public:
	DebrisSystem( const core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	const core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class DebrisSystem

} // namespace blue_sky::ecs
