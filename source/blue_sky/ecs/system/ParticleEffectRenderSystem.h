#pragma once

#include <blue_sky/ecs/component/ParticleEffectComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/ecs/System.h>
#include <core/graphics/VertexBuffer.h>

#include <memory>
#include <vector>

namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky::ecs
{

/**
 * 粒子の効果（ParticleEffectComponent）を、奥の粒から順に描く System
 *
 * 物との境目をぼかすために画面の深度を読むので、ほかの描く System すべての後（大きい priority）に動かす
 */
class ParticleEffectRenderSystem : public core::ecs::System< core::ecs::TransformComponent, ParticleEffectComponent >
{
public:
	explicit ParticleEffectRenderSystem( graphics::GraphicsManager* graphics_manager ) : graphics_manager_( graphics_manager ) { }

	bool is_render_system() const override { return true; }
	void update() override;

private:
	/// 板の頂点（入力レイアウト "sprite" と同じ並び）
	struct Vertex { float x, y, z, u, v, r, g, b, a; };

	/// 描く粒 1 つ
	struct Item
	{
		float depth;
		core::math::Vector center;    ///< 効果の中心
		effect::ParticleState state;
		const effect::Particle* particle;
		const ParticleEffectComponent* effect;
	};

	graphics::GraphicsManager* graphics_manager_;

	std::unique_ptr< core::graphics::VertexBuffer > vertex_buffer_;
	std::size_t vertex_capacity_ = 0;
	std::vector< Item >   items_;       ///< 作業用（毎フレーム作り直す。中身は使い回す）
	std::vector< Vertex > vertices_;    ///< 同上

}; // class ParticleEffectRenderSystem

} // namespace blue_sky::ecs
