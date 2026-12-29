#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 敵が気づく : 見る・聞く・倒れた仲間を見つける。知ったことを PursuitComponent に書く
 *
 * 見る・聞くの基本は PerceptionSystem。ここでは、気づいた理由と、屋根の上・花火・仲間のことを足す。倒された敵を起こすのも、ここ
 */
class EnemySenseSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	EnemySenseSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	void update_enemy( chase::Game& game, chase::Enemy& enemy ) const;
	void see_ground( chase::Game& game, chase::Enemy& enemy ) const;
	void find_downed_enemy( chase::Game& game, chase::Enemy& enemy ) const;
	void see_roof( chase::Game& game, chase::Enemy& enemy ) const;    ///< 警戒してからは、地上から屋根の上も探す。屋根の足音も聞く

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class EnemySenseSystem

} // namespace blue_sky::ecs
