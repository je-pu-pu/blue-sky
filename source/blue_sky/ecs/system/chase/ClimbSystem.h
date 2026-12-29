#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/chase/ClimbComponent.h>

#include <core/ecs/System.h>

#include <optional>

namespace core { class TimeManager; }
namespace core::physics { class PhysicsManager; }

namespace blue_sky::ecs
{

/**
 * 段差や壁をよじ登る : 壁に向かって跳ぶと、手の届く高さなら縁をつかんで登る
 *
 * 高いほど時間がかかる。登っている間は、道具も使えず、動いているのと同じだけ目立ち、音もする
 */
class ClimbSystem : public core::ecs::System< ClimbComponent >
{
public:
	ClimbSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	/// 目の前の、登れる縁の上の足元
	std::optional< core::math::Vector > find_ledge( const chase::Game& game ) const;

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;
};

} // namespace blue_sky::ecs
