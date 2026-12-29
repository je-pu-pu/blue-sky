#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 拾った空き缶を投げる
 *
 * 左ボタンを押している間に力がたまり、離すと投げる。右クリックか、道具を替えるとやめる。
 * 飛んでいる間の動きと音は NoisePropSystem、手に持っている見た目は HeldCanSystem
 */
class CanThrowSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	CanThrowSystem( const core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

	/// たまり具合 (0..1) から、投げる速さ (m/s)
	static float get_throw_speed( float charge );

private:
	void throw_can( chase::Game& game ) const;

	const core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class CanThrowSystem

} // namespace blue_sky::ecs
