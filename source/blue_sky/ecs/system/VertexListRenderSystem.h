#pragma once

#include <blue_sky/ecs/component/VertexListComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/ecs/System.h>

namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky::ecs
{

/**
 * 頂点の一覧（VertexListComponent）を描く System
 */
class VertexListRenderSystem : public core::ecs::System< core::ecs::TransformComponent, VertexListComponent >
{
public:
	explicit VertexListRenderSystem( graphics::GraphicsManager* graphics_manager ) : graphics_manager_( graphics_manager ) { }

	void update() override;

private:
	graphics::GraphicsManager* graphics_manager_;

	void update_entity( const core::ecs::TransformComponent&, VertexListComponent& ) const;
};

} // namespace blue_sky::ecs
