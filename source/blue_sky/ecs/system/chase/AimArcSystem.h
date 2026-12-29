#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }
namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky::ecs
{

/**
 * 投げる物を持っている間、飛ぶ道を宙の粒と、落ちる所の輪で見せる（視点が決まった後に置く）
 *
 * 押し続けるほど道が伸びる。長く押したことが無いうちは、持っているだけで道が伸び縮みし、
 * すぐ離したときは、長く押した場合の道が伸びていくのを見せて、押す長さで変わると伝える
 */
class AimArcSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	AimArcSystem( const core::physics::PhysicsManager* physics_manager, const graphics::GraphicsManager* graphics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), graphics_manager_( graphics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	const core::physics::PhysicsManager* physics_manager_;
	const graphics::GraphicsManager* graphics_manager_;
	const core::TimeManager* time_manager_;

}; // class AimArcSystem

} // namespace blue_sky::ecs
