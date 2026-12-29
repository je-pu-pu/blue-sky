#pragma once

#include <core/ecs/System.h>
#include <core/ecs/component/ModelComponent.h>
#include <core/ecs/component/RenderComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/graphics/ConstantBuffer.h>

#include <memory>

namespace blue_sky::graphics { class GraphicsManager; class StyleLab; }

namespace blue_sky::ecs
{

/**
 * core::ecs::RenderSystem で描くシーンに、手描き風の表現を掛けて画面に出す
 *
 * RenderSystem に同じ StyleLab を渡しておき（絵は StyleLab のテクスチャに描かれる）、RenderSystem の後に動かす。
 * 表現を切っているときは何もしない
 */
class StyleRenderSystem : public core::ecs::System< core::ecs::TransformComponent, core::ecs::ModelComponent, core::ecs::RenderComponent >
{
public:
	StyleRenderSystem( graphics::GraphicsManager* graphics_manager, graphics::StyleLab* style_lab );

	bool is_render_system() const override { return true; }
	void update() override;

private:
	void render_normal_depth();		///< 見えている面の、向きと距離を描く

	graphics::GraphicsManager* graphics_manager_;
	graphics::StyleLab* style_lab_;
	std::unique_ptr< core::graphics::ConstantBuffer > object_constant_buffer_;

}; // class StyleRenderSystem

} // namespace blue_sky::ecs
