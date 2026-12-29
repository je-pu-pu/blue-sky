#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

namespace blue_sky::ecs
{

/// 敵の足元 : 落ちる・着地・歩いた長さ
struct FootingComponent : public core::ecs::Component
{
	float fall_speed = 0.f;				///< 足場を失って落ちる速さ (m/s)
	float land_timer = 0.f;				///< 着地して、動けない残り時間 (s)
	bool  was_airborne = false;

	core::math::Vector position;		///< このフレーム、床に足を付けた位置
	core::math::Vector prev_position;	///< 前のフレームの、その位置
	float walked = 0.f;					///< 歩いた長さ (m)（腕の振りに使う）
	float walk_speed = 0.f;				///< 歩く速さの割合 (0..1)
	float step_distance = 0.f;			///< 前の足音から進んだ距離 (m)
	int   step_count = 0;
};

} // namespace blue_sky::ecs
