#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/chase/Floor.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 自分の動きの音 : 足音（床の素材と、しゃがむ・歩く・走るで変わる）・板のきしみ。敵に聞こえる広さと、耳に聞こえる大きさをそろえる
 */
class PlayerNoiseSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	PlayerNoiseSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	static string_t get_step_name( floor_kind::Floor floor, floor_kind::Step step, int foot );    ///< 足音の名前（床の素材・動き・左右）

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class PlayerNoiseSystem

} // namespace blue_sky::ecs
