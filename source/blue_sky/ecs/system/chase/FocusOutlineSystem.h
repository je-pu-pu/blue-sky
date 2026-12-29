#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky::ecs
{

/**
 * 見ている物の輪郭に、柔らかい光をにじませる（表面を明るくするのは FocusGlowSystem）
 */
class FocusOutlineSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit FocusOutlineSystem( graphics::GraphicsManager* graphics_manager ) : graphics_manager_( graphics_manager ) { }

	bool is_render_system() const override { return true; }
	void update() override;

private:
	graphics::GraphicsManager* graphics_manager_;

}; // class FocusOutlineSystem

} // namespace blue_sky::ecs
