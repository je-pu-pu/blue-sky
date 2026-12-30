#pragma once

#include <core/ecs/Component.h>
#include <core/graphics/Shader.h>
#include <core/graphics/VertexBuffer.h>
#include <core/type.h>

#include <memory>
#include <vector>

namespace blue_sky::ecs
{

/**
 * モデルのファイルを使わずに、頂点の一覧をそのまま描く物（線・点・粒）
 *
 * 線・点・三角形のどれとして描くかは、シェーダーが決める（材質が technique から読み取る）。
 * 描くのは VertexListRenderSystem。位置と向きは、同じ Entity の core::ecs::TransformComponent を使う
 */
struct VertexListComponent : public core::ecs::Component
{
	/// 頂点の並びの名前（GraphicsManager::get_input_layout）と、頂点 1 つの float の数
	struct Layout
	{
		const char_t* name;
		size_t float_count;
	};

	static constexpr Layout LINE = { "pos_color", 7 };			///< 位置・色
	static constexpr Layout POINT = { "drawing_point", 8 };		///< 位置・大きさ・色
	static constexpr Layout PARTICLE = { "pos_norm", 6 };		///< 位置・速さ

	Layout						layout = LINE;
	std::vector< float_t >		vertices;				///< layout の並びで詰めた値
	bool						is_changed = true;		///< vertices を変えた（次に描く前に GPU へ送る）
	bool						is_visible = true;

	core::graphics::ShaderHandle	shader;

	std::unique_ptr< core::graphics::VertexBuffer >	vertex_buffer;			///< 描く System が作り、足りなくなれば作り直す
	size_t											vertex_capacity = 0;	///< vertex_buffer に入る頂点の数

	size_t get_vertex_count() const { return vertices.size() / layout.float_count; }
};

} // namespace blue_sky::ecs
