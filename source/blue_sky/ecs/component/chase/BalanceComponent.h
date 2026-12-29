#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

namespace blue_sky::ecs
{

/// 高い所の細い渡り道での、体の釣り合い
struct BalanceComponent : public core::ecs::Component
{
	bool  is_on_beam = false;
	float time = 0.f;					///< 揺れの時計 (s)
	float amount = 0.f;					///< 揺れの強さ (0..1)。乗ると増え、降りると消える

	// 風 : 吹く前に、音と、吹いてくる向きの筋で分かる（warn_time）。吹く間は、体が横へ押される
	static constexpr float warn_time = 0.9f, blow_time = 1.1f;
	static constexpr float crouch_push = 0.16f, walk_push = 1.f, run_push = 1.75f;    ///< いちばん強いときに押される速さ (m/s)。姿勢が低いほど流されない
	float gust_timer = 2.f;				///< 次に吹きはじめる（前ぶれが始まる）まで (s)
	float gust_time = -1.f;				///< 前ぶれが始まってからの時間 (s)。負なら吹いていない
	core::math::Vector wind;			///< 風の向き（渡り道に直角）
};

} // namespace blue_sky::ecs
