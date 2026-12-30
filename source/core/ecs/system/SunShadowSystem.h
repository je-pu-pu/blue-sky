#pragma once

#include <core/ecs/System.h>
#include <core/ecs/component/ModelComponent.h>
#include <core/ecs/component/ShadowCasterComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/graphics/ConstantBuffer.h>
#include <core/graphics/DepthTexture.h>
#include <core/graphics/InstanceBuffer.h>
#include <core/graphics/SunView.h>

#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

namespace core::graphics { class GraphicsManager; class Mesh; }

namespace core::ecs
{

/**
 * 太陽の影の絵を描く（media/shader/sun_shadow.hlsl の sun_light が読む）
 *
 * 絵は 2 枚に分ける。動かない物はステージの全体を 1 回だけ描いて使い回し、動く物は見ている所のまわりだけを毎フレーム描く。
 * 物を描く System（RenderSystem）より前に動かす。骨で動くモデルには対応していない
 */
class SunShadowSystem : public System< TransformComponent, ModelComponent, ShadowCasterComponent >
{
public:
	static constexpr uint_t static_size = 4096, dynamic_size = 2048;	///< 絵の 1 辺の画素の数
	static constexpr float_t dynamic_range = 40.f;						///< 動く物の影を出す範囲の幅 (m)。1 画素が約 2cm

	/// @param lower, upper 動かない物がすべて入る箱（影の絵に写す範囲）
	SunShadowSystem( core::graphics::GraphicsManager*, const Vector& lower, const Vector& upper );
	~SunShadowSystem() override;

	void update() override;

private:
	/// シェーダーに渡す値（sun_shadow.hlsl の SunShadowConstantBuffer）
	struct ConstantBufferData
	{
		Matrix static_matrix, dynamic_matrix;
		float_t static_texel_uv = 0.f, static_texel = 0.f;		///< 1 画素の幅（絵の上・世界の m）。0 なら影なし
		float_t dynamic_texel_uv = 0.f, dynamic_texel = 0.f;
	};

	void render( core::graphics::DepthTexture&, const core::graphics::SunView&, bool is_static );

	core::graphics::GraphicsManager* graphics_manager_;
	Vector lower_, upper_;

	std::unique_ptr< core::graphics::DepthTexture > static_texture_, dynamic_texture_;
	std::unique_ptr< core::graphics::ConstantBuffer > constant_buffer_;
	std::unique_ptr< core::graphics::InstanceBuffer > instance_buffer_;

	std::optional< Vector > light_;				///< 動かない物の絵を描いたときの、光の向き。変わったら描き直す
	core::graphics::SunView static_view_;
	std::unordered_map< const core::graphics::Mesh*, std::vector< Matrix > > matrices_;	///< 形ごとの、物体 → 絵の行列（入れ物を使い回す）

}; // class SunShadowSystem

} // namespace core::ecs
