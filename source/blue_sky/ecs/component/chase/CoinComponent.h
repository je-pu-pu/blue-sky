#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

namespace blue_sky::ecs
{

/// 町に落ちている、光る硬貨。近づくだけで拾う。寄り道の先や、滑車で滑る道を、文字を使わずに教える
struct CoinComponent : public core::ecs::Component
{
	static constexpr float reach = 1.1f;			///< 体の真ん中から、これより近ければ拾う (m)
	static constexpr float fly_time = 0.22f;		///< 拾ってから、手元へ飛んでくる時間 (s)

	core::math::Vector home;
	bool  is_taken = false;
	float fly_timer = 0.f;							///< 手元へ飛んでくる残り時間 (s)
	float spin = 0.f;								///< 回っている角度 (rad)
	float glow = 1.f;								///< にじむ光の、ふだんの明るさ
};

/// 拾った硬貨の数（プレイヤーが持つ）
struct CoinPurseComponent : public core::ecs::Component
{
	static constexpr float streak_time = 4.f;		///< この間に次を拾えば、続けて拾ったことになる (s)
	static constexpr int   notes = 10;				///< 上がっていく音の数（音は coin-1 〜 coin-10）

	int   count = 0;
	int   streak = 0;								///< 続けて拾った数。拾う音の高さになる
	float streak_timer = 0.f;
};

} // namespace blue_sky::ecs
