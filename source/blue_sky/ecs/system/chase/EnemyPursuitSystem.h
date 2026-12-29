#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 見つけた相手を追う : 必ず相手のいる所へ進み、状態に合わせて歩く速さを決める
 *
 * 歩くのは PatrolSystem。歩ける面の外にいる相手には、ここで直にそばまで寄る
 */
class EnemyPursuitSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	EnemyPursuitSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	void update_enemy( chase::Game& game, chase::Enemy& enemy ) const;
	void lead_enemy( chase::Game& game, chase::Enemy& enemy ) const;    ///< 歩ける面の外（塔のわき など）にいる相手の、すぐそばまで寄せる

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class EnemyPursuitSystem

} // namespace blue_sky::ecs
