#pragma once

#include <Scene/ChaseStageLayout.h>

#include <core/ecs/Component.h>

#include <cstddef>
#include <vector>

namespace blue_sky::ecs
{

/// 屋根の見張りと、道の門番（持ち場を回る。屋根の見張りが地上へ下りるのは、自分で見つけた相手を追うときだけ）
struct SentryComponent : public core::ecs::Component
{
	chase_stage::Rect area{};			///< 歩ける屋根の範囲
	std::vector< chase_stage::Post > posts;	///< 順に立つ所（空にしない）
	bool is_guard = false;				///< 門番 : 物音がすると、持ち場を離れて調べに行く。探し終えたら戻る
	bool holds_post = false;			///< 立ち番 : 物音がしても、そちらを向くだけで離れない。離れるのは、自分で見つけた相手を追うときだけ
	std::size_t post = 0;				///< 向かっている持ち場
	float post_timer = 0.f;				///< 持ち場に着いてからの時間 (s)
};

} // namespace blue_sky::ecs
