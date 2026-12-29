#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 敵が、最後に知った所まで行き、まわりを探す。見つからなければ、あきらめて巡回に戻る
 *
 * 品物が無いのに気づくのも、ここ
 */
class EnemySearchSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	EnemySearchSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	void update_enemy( chase::Game& game, chase::Enemy& enemy ) const;
	void search( chase::Game& game, chase::Enemy& enemy ) const;
	void watch_item( chase::Game& game, chase::Enemy& enemy ) const;    ///< 品物の無い台を見ていると、盗まれたのに気づく
	void search_around( chase::Game& game, chase::Enemy& enemy ) const;    ///< 着いた所で、周りと隠れ場所を見て回る
	core::math::Vector find_lookout( const chase::Game& game, const core::math::Vector& target, const core::math::Vector& from ) const;    ///< 屋根の上の target が見える所
	std::optional< core::math::Vector > find_climb_goal( const chase::Game& game, const chase::Enemy& enemy, const core::math::Vector& target ) const;    ///< target が階段や板の途中なら、通り抜けて行く先の端
	bool can_reach( const chase::Game& game, const chase::Enemy& enemy, const core::math::Vector& goal ) const;    ///< goal のそばまで歩いて行けるか

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class EnemySearchSystem

} // namespace blue_sky::ecs
