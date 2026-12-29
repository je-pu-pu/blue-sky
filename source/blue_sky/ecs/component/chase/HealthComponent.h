#pragma once

#include <core/ecs/Component.h>

namespace blue_sky::ecs
{

/// 体力と、けがをした後に残る影響
struct HealthComponent : public core::ecs::Component
{
	float hp  = 100.f;
	float max = 100.f;

	float hurt_timer = 0.f;		///< 撃たれてから、体力が戻りはじめるまでの残り時間 (s)
	float slow_timer = 0.f;		///< 撃たれて足が鈍っている残り時間 (s)
	bool  is_shot_down = false;	///< 撃たれて倒れたか（倒れた理由の文に使う）

	// 画面の演出の残り時間 (s)
	float hit_flash  = 0.f;		///< 弾が当たった
	float miss_flash = 0.f;		///< 弾が外れて、そばを通った
	float fall_flash = 0.f;		///< 高い所から落ちた
};

} // namespace blue_sky::ecs
