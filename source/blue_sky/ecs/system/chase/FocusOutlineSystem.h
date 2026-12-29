#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky::ecs
{

/**
 * 見ている物の輪郭に、柔らかい光をにじませる（表面を明るくするのは FocusGlowSystem）。投げる物の落ちる所にも、同じ光の線で輪を描く
 */
class FocusOutlineSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	FocusOutlineSystem( graphics::GraphicsManager* graphics_manager, const core::physics::PhysicsManager* physics_manager ) : graphics_manager_( graphics_manager ), physics_manager_( physics_manager ) { }

	bool is_render_system() const override { return true; }
	void update() override;

private:
	void draw_landing( const chase::Game& game ) const;

	graphics::GraphicsManager* graphics_manager_;
	const core::physics::PhysicsManager* physics_manager_;

}; // class FocusOutlineSystem

} // namespace blue_sky::ecs
