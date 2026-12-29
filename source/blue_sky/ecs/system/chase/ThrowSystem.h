#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 花火・煙玉・空き缶・パチンコの石を、狙った向きへ、狙った強さで投げる（操作はどれも同じ）
 *
 * 左ボタンを押している間に力がたまり、離すと投げる。右クリックか、道具を替えるとやめる。
 * 飛んでいる間の動きは ThrownItemSystem（空き缶は NoisePropSystem）、手に持っている見た目は HeldItemSystem、落ちる所の光は ThrowAimSystem
 */
class ThrowSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	ThrowSystem( const core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	/// パチンコを引いている間の、腕の疲れ : 手がぶれ始め、最後は構えが解ける
	void strain_arm( chase::Game& game, float dt ) const;
	void stop_charge( chase::Game& game ) const;
	void throw_item( chase::Game& game ) const;

	const core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class ThrowSystem

} // namespace blue_sky::ecs
