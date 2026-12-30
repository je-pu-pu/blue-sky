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
 * 絵は 2 枚に分ける。近くの絵は、見ている所のまわりの物をすべて、毎フレーム細かく描く。
 * 全体の絵は、ステージの動かない物を 1 回だけ描いて使い回す（近くの絵の外で使う）。
 * 物を描く System（RenderSystem）より前に動かす。骨で動くモデルには対応していない
 */
class SunShadowSystem : public System< TransformComponent, ModelComponent, ShadowCasterComponent >
{
public:
	static constexpr uint_t near_size = 4096, whole_size = 8192;	///< 絵の 1 辺の画素の数
	static constexpr float_t near_range = 40.f;						///< 近くの絵に写す範囲の幅 (m)。1 画素が約 1cm

	/// @param lower, upper 動かない物がすべて入る箱（影の絵に写す範囲）
	SunShadowSystem( core::graphics::GraphicsManager*, const Vector& lower, const Vector& upper );
	~SunShadowSystem() override;

	void update() override;

private:
	/// シェーダーに渡す値（sun_shadow.hlsl の SunShadowConstantBuffer）
	struct ConstantBufferData
	{
		Matrix near_matrix, whole_matrix;
		float_t near_texel_uv = 0.f, near_texel = 0.f;		///< 1 画素の幅（絵の上・世界の m）。0 なら影なし
		float_t whole_texel_uv = 0.f, whole_texel = 0.f;
	};

	/// 絵 1 枚を描く
	/// @param is_static_only 動かない物だけを描くか
	void render( core::graphics::DepthTexture&, const core::graphics::SunView&, bool is_static_only );

	core::graphics::GraphicsManager* graphics_manager_;
	Vector lower_, upper_;

	std::unique_ptr< core::graphics::DepthTexture > near_texture_, whole_texture_;
	std::unique_ptr< core::graphics::ConstantBuffer > constant_buffer_;
	std::unique_ptr< core::graphics::InstanceBuffer > instance_buffer_;

	std::optional< Vector > light_;				///< 全体の絵を描いたときの、光の向き。変わったら描き直す
	core::graphics::SunView whole_view_;
	std::unordered_map< const core::graphics::Mesh*, std::vector< Matrix > > matrices_;	///< 形ごとの、物体 → 絵の行列（入れ物を使い回す）

}; // class SunShadowSystem

} // namespace core::ecs
