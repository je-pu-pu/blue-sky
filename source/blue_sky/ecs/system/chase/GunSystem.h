#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 敵の射撃 : 腕がゆっくり上がってこちらを向き、「カチッ」と狙いが定まり、少し置いてから連射する
 *
 * この間に物陰へ入れば当たらない。2 体が同時に構えないよう、もう 1 体は少し待つ。
 * 当たると HealthComponent が減り、続けて当たると足が鈍る
 */
class GunSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	GunSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	void update_enemy( chase::Game& game, chase::Enemy& enemy ) const;
	void update_burst( chase::Game& game, chase::Enemy& enemy ) const;    ///< 連射の続き
	std::optional< core::math::Vector > find_shot_target( chase::Game& game, const chase::Enemy& enemy ) const;    ///< 弾の届く、狙う所（胸か頭）。無ければ撃てない

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class GunSystem

} // namespace blue_sky::ecs
