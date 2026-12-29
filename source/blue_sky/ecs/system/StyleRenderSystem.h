#pragma once

#include <core/ecs/System.h>
#include <core/ecs/component/ModelComponent.h>
#include <core/ecs/component/RenderComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/graphics/ConstantBuffer.h>
#include <core/graphics/InstanceBuffer.h>

#include <blue_sky/graphics/BoxVisibility.h>
#include <blue_sky/graphics/StyleObjects.h>

#include <map>
#include <memory>
#include <set>
#include <utility>
#include <vector>

namespace blue_sky::graphics { class GraphicsManager; class Mesh; class Model; class StyleLab; }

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

	/// 画面に入りうる物体
	struct Visible
	{
		const core::ecs::TransformComponent* transform;
		const graphics::Model* model;
		Matrix world;
		bool is_foreground;

		bool is_in( graphics::ObjectLayer layer ) const { return layer == graphics::ObjectLayer::ALL || is_foreground == ( layer == graphics::ObjectLayer::FOREGROUND ); }
	};

	/// 形を囲む箱（形ごとに 1 回だけ求める。元の面が読み直されたら求め直す）
	struct MeshBox
	{
		std::shared_ptr< const void > source;
		graphics::ModelBox box;
	};

	/**
	 * 同じ形の物体をまとめて描く組
	 *
	 * 行列の入れ物は組ごとに持ち、1 フレームに 1 回だけ書く。
	 * 1 つの入れ物を 1 フレームに何度も書き換えると、GPU が使い終わるのを待たされ、フレームの間隔が乱れる
	 */
	struct Batch
	{
		std::vector< Matrix > worlds;
		std::unique_ptr< core::graphics::InstanceBuffer > buffer;
	};

	void collect_visible();
	void prepare_batches( graphics::ObjectLayer layer );
	const graphics::ModelBox* get_box( const graphics::Mesh& mesh );
	core::graphics::ConstantBuffer& get_object_constant_buffer( std::size_t index );

	graphics::GraphicsManager* graphics_manager_;
	graphics::StyleLab* style_lab_;
	std::vector< Visible > visible_;								///< このフレームに描く物体（同じフレームで何度も描くので、始めに 1 回だけ集める）
	std::map< const graphics::Mesh*, MeshBox > mesh_boxes_;
	std::map< std::pair< graphics::ObjectLayer, const graphics::Model* >, Batch > batches_;
	std::set< graphics::ObjectLayer > ready_layers_;				///< このフレームの batches_ を作り終えた層
	std::vector< std::unique_ptr< core::graphics::ConstantBuffer > > object_constant_buffers_;	///< 物体ごとの定数（筆は、物体をまとめて集めてから描く）

}; // class StyleRenderSystem

} // namespace blue_sky::ecs
