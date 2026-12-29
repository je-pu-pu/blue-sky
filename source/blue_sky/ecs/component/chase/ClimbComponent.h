#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

namespace blue_sky::ecs
{

/// 段差や壁をよじ登っている様子
struct ClimbComponent : public core::ecs::Component
{
	static constexpr float min_height = 0.6f;		///< これより低い段差は、ふつうに跳び乗る (m)
	static constexpr float max_height = 2.5f;		///< 手が届いて、登れる高さ (m)。1 階ぶん（3.2m）は、足場が無いと届かない
	static constexpr float noise_radius = 5.f;		///< 登る音が敵に届く距離 (m)

	/// 登るのにかかる時間 (s)。高いほど長く、その間は身動きが取れない
	static constexpr float get_time( float height, bool is_hurt ) { return ( 0.35f + 0.85f * height ) * ( is_hurt ? 1.6f : 1.f ); }

	bool  is_climbing = false;
	core::math::Vector from;						///< 登り始めた足元
	core::math::Vector to;							///< 登り切った足元
	float time = 1.f;								///< かかる時間 (s)
	float clock = 0.f;								///< 始めてからの時間 (s)
};

} // namespace blue_sky::ecs
