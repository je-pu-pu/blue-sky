#pragma once

#include <core/ecs/Component.h>

namespace blue_sky::ecs
{

/// 体力と、けがをした後に残る影響
struct HealthComponent : public core::ecs::Component
{
	float hp  = 100.f;
	float max = 100.f;

	/// けがの重さ。体力で決まり、すっかり戻るまで続く
	enum class Wound
	{
		None,
		Hurt,		///< けが : 走れず、歩くのも遅い
		Deep,		///< 深手 : しゃがんで歩くより遅い。追われていたら、逃げ切れない
	};
	static constexpr float hurt_time = 8.f;		///< けがをしてから、治りはじめるまでの時間 (s)
	static constexpr float recover_rate = 1.f;		///< 動き回っている間の、治る速さ (1 秒あたりの体力)。遅いので、けがをしないことに意味がある
	static constexpr float rest_time = 1.f;			///< しゃがむか隠れているときに、けがをしてから治りはじめるまでの時間 (s)
	static constexpr float rest_rate = 25.f;		///< しゃがむか隠れているときの、治る速さ。深手でも、数秒でまた走れる
	static constexpr float deep_hp = 50.f;		///< これ以下で深手
	Wound get_wound() const { return hp <= deep_hp ? Wound::Deep : hp < max - 0.5f ? Wound::Hurt : Wound::None; }

	float hurt_timer = 0.f;		///< 撃たれてから、体力が戻りはじめるまでの残り時間 (s)
	bool  is_shot_down = false;	///< 撃たれて倒れたか（倒れた理由の文に使う）

	// 画面の演出の残り時間 (s)
	float hit_flash  = 0.f;		///< 弾が当たった
	float miss_flash = 0.f;		///< 弾が外れて、そばを通った
	float fall_flash = 0.f;		///< 高い所から落ちた
};

} // namespace blue_sky::ecs
