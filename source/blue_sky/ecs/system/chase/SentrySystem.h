#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 屋根の見張り : 持ち場を回り、気づいた方を屋根の端から見張る
 *
 * 自分で見つけた相手を追うとき・持ち場へ戻るときは、PatrolSystem に任せる
 */
class SentrySystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	SentrySystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	void update_enemy( chase::Game& game, chase::Enemy& enemy ) const;
	void keep_attention( chase::Enemy& enemy, float dt ) const;		///< 門番が、物音へ目をそらしている間

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class SentrySystem

} // namespace blue_sky::ecs
