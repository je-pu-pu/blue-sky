#pragma once

#include <core/ecs/Component.h>

#include <cstddef>

namespace blue_sky::ecs
{

/// 隠れ場所への出入り
struct HidingComponent : public core::ecs::Component
{
	enum class Phase { None, Entering, Inside, Leaving };

	Phase phase = Phase::None;
	std::size_t hideout = 0;			///< 入っている隠れ場所（phase が None でないとき）
	float timer = 0.f;					///< 出入りの残り時間 (s)
	bool  is_seen = false;				///< はっきり見つかった後で、入る所を見られたか（敵が引き出しに来る）。見られていなければ、いつまでいても見つからない
	float shutter = 0.f;				///< 覆いの閉じ具合 (0..1)
};

} // namespace blue_sky::ecs
