#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 自分の体の構え : しゃがむ・走る（息が続く間だけ）・左右を覗く
 */
class PostureSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	PostureSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	void update_crouch( chase::Game& game ) const;
	void update_run( chase::Game& game ) const;
	void update_lean( chase::Game& game ) const;

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class PostureSystem

} // namespace blue_sky::ecs
