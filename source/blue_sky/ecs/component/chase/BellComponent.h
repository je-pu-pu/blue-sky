#pragma once

#include <core/ecs/Component.h>
#include <core/type.h>

namespace blue_sky::ecs
{

/// つり下がった鐘。空き缶か石を当てると鳴り、遠くの敵まで音の所へ引き寄せる（何度でも使える）
struct BellComponent : public core::ecs::Component
{
	static constexpr float radius = 0.42f;		///< 当たりの半径 (m)。投げて当てやすいよう、見た目より少し大きい
	static constexpr float drop = 0.35f;		///< つり下げた所から、当たりの真ん中まで (m)
	static constexpr float silent = 100.f;		///< ring_age がこれなら、鳴っていない

	float size = 1.f;							///< 大きさ。当たりの半径と、つり下げた所からの長さに掛ける
	float loudness = 2.6f;						///< 聞こえる距離（敵の聴力 10m の何倍か）。音の波も、ここまで広がる
	string_t sound = "bell";					///< 音の名前。低い響きは、後ろに -low を付けた別の音
	float period = 1.2f;						///< 1 往復の時間 (s)。音の中で鳴り直す間隔（make_chase_assets.py）と合わせる
	float yaw = 0.f;							///< 揺れる向き（つっている腕木に直角）

	float noise_timer = 0.f;					///< 敵に聞こえる残り時間 (s)
	float cooldown = 0.f;						///< 同じ物が続けて当たったことにしない時間 (s)
	float ring_age = silent;					///< 鳴らされてからの時間 (s)
	float swing = 0.f, swing_velocity = 0.f;	///< 揺れの角度 (rad) と速さ
};

} // namespace blue_sky::ecs
