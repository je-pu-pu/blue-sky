#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }
namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky::ecs
{

/**
 * 投げる物を持っている間、落ちる所を、見ている物が光るのと同じ白い光で示す（視点が決まった後に決める）
 *
 * 押し続けるほど、光が遠くへ動いて明るくなる。飛ぶ道や印は出さない。
 * すぐ離したときは、長く押した場合の落ちる所まで光が動いていくのを見せて、押す長さで変わると伝える
 */
class ThrowAimSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	ThrowAimSystem( const core::physics::PhysicsManager* physics_manager, graphics::GraphicsManager* graphics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), graphics_manager_( graphics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	const core::physics::PhysicsManager* physics_manager_;
	graphics::GraphicsManager* graphics_manager_;
	const core::TimeManager* time_manager_;

}; // class ThrowAimSystem

} // namespace blue_sky::ecs
