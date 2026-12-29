#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 敵の足を床に付ける。床が無ければ落とし、着地したら少しの間動けなくする
 */
class EnemyFootingSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	EnemyFootingSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	void update_enemy( chase::Game& game, chase::Enemy& enemy ) const;

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class EnemyFootingSystem

} // namespace blue_sky::ecs
