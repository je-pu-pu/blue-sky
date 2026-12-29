#pragma once

#include <blue_sky/effect/ParticleEffect.h>
#include <core/ecs/Component.h>
#include <core/ecs/type.h>

#include <optional>

namespace blue_sky::ecs
{

/**
 * 粒子の効果 1 つ（煙・土ぼこりなど）
 *
 * 出し方 : Entity に TransformComponent（効果の中心）とこの部品を付け、setting を入れる。
 * 粒は次の更新で ParticleEffectSystem が用意し、消えきったら Entity ごと片付ける。ParticleEffectRenderSystem が描く。
 * 位置は毎フレーム読むので、中心を動かせば、粒もいっしょに動く
 */
struct ParticleEffectComponent : public core::ecs::Component
{
	// --- 使う側が書く ---

	const effect::ParticleEffectSetting* setting = nullptr;    ///< 効果の種類。効果が消えるまで残っている物を指す
	std::optional< core::ecs::EntityId > ignored_entity;       ///< 壁や陰を調べるときに、無い物として扱う物（投げた人など）
	float fade_time = 0.f;     ///< 途中で消すときに、薄れきるまでの時間 (s) を入れる。0 なら最後まで出す

	// --- ParticleEffectSystem が書く ---

	std::vector< effect::Particle > particles;    ///< 空なら、まだ用意していない
	float age    = 0.f;        ///< 出てからの時間 (s)
	float radius = 0.1f;       ///< 粒の広がりの大きさ (m)。日の来る側を明るくするのに使う
	float fade   = 1.f;        ///< 全体の濃さに掛ける値

}; // struct ParticleEffectComponent

} // namespace blue_sky::ecs
