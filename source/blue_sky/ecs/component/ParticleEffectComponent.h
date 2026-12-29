#pragma once

#include <blue_sky/effect/ParticleEffect.h>
#include <core/ecs/Component.h>

namespace blue_sky::ecs
{

/**
 * 出ている粒子の効果 1 つ（煙・土ぼこりなど）
 *
 * ParticleEffectSystem::emit が作り、消えたら ParticleEffectSystem が Entity ごと消す。
 */
struct ParticleEffectComponent : public core::ecs::Component
{
	const effect::ParticleEffectSetting* setting = nullptr;    ///< 効果の種類。効果が消えるまで残っている物を指す
	std::vector< effect::Particle > particles;

	core::math::Vector center;
	float age    = 0.f;        ///< 出てからの時間 (s)
	float radius = 1.f;        ///< 粒の広がりの大きさ (m)。日の来る側を明るくするのに使う

	float fade_time = 0.f;     ///< 途中で消すときに、薄れきるまでの時間 (s)。0 なら最後まで出す
	float fade      = 1.f;     ///< 全体の濃さに掛ける値

}; // struct ParticleEffectComponent

} // namespace blue_sky::ecs
