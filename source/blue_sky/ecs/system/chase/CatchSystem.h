#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 捕まる判定 : 見つけて追ってくる敵が、手の届く所まで来ると腕を伸ばし、離れずにいると捕まる
 */
class CatchSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	CatchSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	bool can_catch( const chase::Game& game, const chase::Enemy& enemy ) const;    ///< 手が届くか（壁越し・高さの違う所は届かない）

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class CatchSystem

} // namespace blue_sky::ecs
