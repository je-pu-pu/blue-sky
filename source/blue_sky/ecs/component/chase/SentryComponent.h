#pragma once

#include <core/ecs/Component.h>

#include <cstddef>

namespace blue_sky::ecs
{

/// 屋根の見張り（持ち場を回る。地上へ下りるのは、自分で見つけた相手を追うときだけ）
struct SentryComponent : public core::ecs::Component
{
	std::size_t post = 0;				///< 向かっている持ち場
	float post_timer = 0.f;				///< 持ち場に着いてからの時間 (s)
};

} // namespace blue_sky::ecs
