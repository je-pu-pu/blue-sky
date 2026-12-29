#pragma once

#include <core/ecs/System.h>
#include <core/ecs/component/ModelComponent.h>
#include <core/ecs/component/RenderComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/graphics/ConstantBuffer.h>

#include <blue_sky/graphics/StyleObjects.h>

#include <memory>
#include <vector>

namespace blue_sky::graphics { class GraphicsManager; class Model; class StyleLab; }

namespace blue_sky::ecs
{

/**
 * core::ecs::RenderSystem で描くシーンに、手描き風の表現を掛けて画面に出す
 *
 * RenderSystem に同じ StyleLab を渡しておき（絵は StyleLab のテクスチャに描かれる）、RenderSystem の後に動かす。
 * 表現を切っているときは何もしない
 */
class StyleRenderSystem : public core::ecs::System< core::ecs::TransformComponent, core::ecs::ModelComponent, core::ecs::RenderComponent >, private graphics::StyleObjects
{
public:
	StyleRenderSystem( graphics::GraphicsManager* graphics_manager, graphics::StyleLab* style_lab );

	bool is_render_system() const override { return true; }
	void update() override;

private:
	// StyleObjects
	void render_normal_depth( graphics::ObjectLayer layer ) override;
	void for_each_stroke_object( const std::function< void( const graphics::StrokeObject& ) >& function, graphics::ObjectLayer layer ) override;
	void restore_depth() override;

	void render_objects( const char_t* shader_name, graphics::ObjectLayer layer );

	/// 見えている物体を 1 個ずつ渡す（物体の定数バッファも渡す。中身は受け取った側が書く）
	void for_each_visible( const std::function< void( const core::ecs::TransformComponent&, const graphics::Model&, core::graphics::ConstantBuffer& ) >& function, graphics::ObjectLayer layer );

	graphics::GraphicsManager* graphics_manager_;
	graphics::StyleLab* style_lab_;
	std::vector< std::unique_ptr< core::graphics::ConstantBuffer > > object_constant_buffers_;	///< 物体ごとの定数（筆は、物体をまとめて集めてから描く）

}; // class StyleRenderSystem

} // namespace blue_sky::ecs
