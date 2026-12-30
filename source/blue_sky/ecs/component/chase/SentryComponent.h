#pragma once

#include <blue_sky/chase/ChaseStageLayout.h>

#include <core/ecs/Component.h>

#include <cstddef>
#include <vector>

namespace blue_sky::ecs
{

/**
 * 屋根の見張りと、道の門番（持ち場を回る）
 *
 * 屋根の見張りが地上へ下りるのは、自分で見つけた相手を追うときだけ。
 * 門番は、警報が鳴っても、仲間が倒れても、相手を見つけても離れない。物音がすると、しばらくそちらへ目をそらす
 */
struct SentryComponent : public core::ecs::Component
{
	chase_stage::Rect area{};			///< 歩ける屋根の範囲
	std::vector< chase_stage::Post > posts;	///< 順に立つ所（空にしない）
	static constexpr float distracted_time = 14.f;	///< 門番が、物音の方へ目をそらしている時間 (s)
	static constexpr float notice_rate = 4.f;		///< 門番が、目の前を通る相手に気づく速さの倍率。走り抜けられないようにする

	bool  is_gatekeeper = false;
	float view_half_angle = 0.7854f;	///< 見える範囲の、左右の半分の角度。目をそらしている間は狭くなる
	float distracted_timer = 0.f;		///< 目をそらしている残り時間 (s)
	std::size_t post = 0;				///< 向かっている持ち場
	float post_timer = 0.f;				///< 持ち場に着いてからの時間 (s)
};

} // namespace blue_sky::ecs
