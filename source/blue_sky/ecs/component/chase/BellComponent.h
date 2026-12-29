#pragma once

#include <core/ecs/Component.h>

namespace blue_sky::ecs
{

/// つり下がった鐘。空き缶か石を当てると鳴り、遠くの敵まで音の所へ引き寄せる（何度でも使える）
struct BellComponent : public core::ecs::Component
{
	static constexpr float radius = 0.42f;		///< 当たりの半径 (m)。投げて当てやすいよう、見た目より少し大きい
	static constexpr float drop = 0.35f;		///< つり下げた所から、当たりの真ん中まで (m)
	static constexpr float loudness = 2.6f;		///< 約 26m 先まで聞こえる

	float noise_timer = 0.f;					///< 敵に聞こえる残り時間 (s)
	float cooldown = 0.f;						///< 同じ物が続けて当たったことにしない時間 (s)
	float yaw = 0.f;							///< 揺れる向き
	float swing = 0.f, swing_velocity = 0.f;	///< 揺れの角度 (rad) と速さ
};

} // namespace blue_sky::ecs
