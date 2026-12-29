#pragma once

#include <blue_sky/ecs/component/chase/TrailComponent.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky::ecs
{

/**
 * 石の飛んだ跡を描く
 *
 * 石に近い所ほど細く濃く、古い所ほど、風にほどけるように広がって薄れる。壁の向こうの跡は見せない
 */
class TrailRenderSystem : public core::ecs::System< TrailComponent >
{
public:
	TrailRenderSystem( graphics::GraphicsManager* graphics_manager, const core::physics::PhysicsManager* physics_manager ) : graphics_manager_( graphics_manager ), physics_manager_( physics_manager ) { }

	bool is_render_system() const override { return true; }
	void update() override;

private:
	graphics::GraphicsManager* graphics_manager_;
	const core::physics::PhysicsManager* physics_manager_;

}; // class TrailRenderSystem

} // namespace blue_sky::ecs
