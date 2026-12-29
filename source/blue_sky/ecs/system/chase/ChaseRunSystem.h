#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 1 回の終わり : 終わりの演出が済んだら、最初の状態へ戻す
 *
 * 逃げ切ったことは EscapeSystem、捕まった・倒れたことは chase::fail_run() が書く
 */
class ChaseRunSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	ChaseRunSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	void begin_replay( chase::Game& game ) const;		///< 気づかれた瞬間を見せ直す
	void update_end( chase::Game& game ) const;

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class ChaseRunSystem

} // namespace blue_sky::ecs
