#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 投げる物を持っている間、落ちる所を決める（視点が決まった後）。FocusOutlineSystem が、見ている物の輪郭と同じ光る線で描く
 *
 * 押し続けるほど、輪が遠くへ動いて明るくなる。飛ぶ道は出さない。
 * すぐ離したときは、長く押した場合の落ちる所まで輪が動いていくのを見せて、押す長さで変わると伝える
 */
class ThrowAimSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	ThrowAimSystem( const core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	const core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class ThrowAimSystem

} // namespace blue_sky::ecs
