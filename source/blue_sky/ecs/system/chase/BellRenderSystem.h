#pragma once

#include <blue_sky/ecs/component/chase/BellComponent.h>

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>

namespace core::physics { class PhysicsManager; }
namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky::ecs
{

/**
 * 鐘の音の波を描く
 *
 * 鳴るたびに、鐘から金色の輪が、敵に聞こえる距離まで広がる。鐘のまわりには短い光の線が飛び、波が届くと画面のふちが淡く光る。
 * 建物の向こうの輪は見せない
 */
class BellRenderSystem : public core::ecs::System< BellComponent, core::ecs::TransformComponent >
{
public:
	BellRenderSystem( graphics::GraphicsManager* graphics_manager, const core::physics::PhysicsManager* physics_manager ) : graphics_manager_( graphics_manager ), physics_manager_( physics_manager ) { }

	bool is_render_system() const override { return true; }
	void update() override;

private:
	graphics::GraphicsManager* graphics_manager_;
	const core::physics::PhysicsManager* physics_manager_;

}; // class BellRenderSystem

} // namespace blue_sky::ecs
