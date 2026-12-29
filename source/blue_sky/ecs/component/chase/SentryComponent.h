#pragma once

#include <Scene/ChaseStageLayout.h>

#include <core/ecs/Component.h>

#include <cstddef>
#include <vector>

namespace blue_sky::ecs
{

/// 屋根の見張り（持ち場を回る。地上へ下りるのは、自分で見つけた相手を追うときだけ）
struct SentryComponent : public core::ecs::Component
{
	chase_stage::Rect area{};			///< 歩ける屋根の範囲
	std::vector< chase_stage::Post > posts;	///< 順に立つ所（空にしない）
	std::size_t post = 0;				///< 向かっている持ち場
	float post_timer = 0.f;				///< 持ち場に着いてからの時間 (s)
};

} // namespace blue_sky::ecs
