#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 自分の動きの音 : 足音・板のきしみ・鉄板。敵に聞こえる広さと、耳に聞こえる大きさをそろえる
 */
class PlayerNoiseSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	PlayerNoiseSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	void play_footstep( chase::Game& game, float volume ) const;    ///< 立っている所に合う足音を鳴らす

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class PlayerNoiseSystem

} // namespace blue_sky::ecs
