#pragma once

#include <blue_sky/ecs/component/chase/ChaseInputComponent.h>

#include <core/ecs/Component.h>
#include <core/ecs/type.h>
#include <core/math/Vector.h>

#include <optional>

namespace blue_sky::ecs
{

/// 自分の道具 : 選んでいる物・投げている物・双眼鏡
struct ToolComponent : public core::ecs::Component
{
	ChaseItem selected = ChaseItem::None;
	float switch_timer = 0.f;							///< 道具の絵を弾ませる残り時間 (s)

	// 投げる（花火・煙玉・空き缶・パチンコで共通。ThrowSystem）
	std::optional< core::ecs::EntityId > held_can;		///< 持っている空き缶（1 個まで）
	bool  is_charging = false;							///< 投げる力をためているか
	ChaseItem charge_item = ChaseItem::None;			///< ためている物（途中で道具を替えたら、やめる）
	float charge = 0.f;									///< たまり具合 (0..1)
	bool  has_held = false;								///< 長く押して投げたことがあるか（まだなら、押す長さで変わることを見せて伝える）
	static constexpr float hint_time = 1.3f;
	float hint_timer = 0.f;								///< すぐ離したときに、長く押した場合の飛ぶ道を見せる残り時間 (s)
	ChaseItem hint_item = ChaseItem::None;
	float sling_zoom = 0.f;								///< パチンコを引いて、狙いに集中した具合 (0..1)

	// 双眼鏡
	bool  is_looking = false;							///< のぞいているか
	float binoculars = 0.f;								///< 目に当てた具合 (0..1)
	int   zoom_step = 0;								///< 倍率の段 (0..2)
	float zoom = 3.f;									///< いまの倍率（段の倍率へ、なめらかに近づく）
	float default_fov = 90.f;							///< のぞいていないときの視野 (度)

	// 効いている道具
	static constexpr int umbrella_start = 3;			///< 傘の、開始・やり直しのときの数
	int   umbrella_count = umbrella_start;				///< 傘の残り（空中で開くたびに 1 つ使う）
	static constexpr int firework_start = 2;			///< 花火の、開始・やり直しのときの数（使い放題だと、空き缶を投げる理由がなくなる）
	int   firework_count = firework_start;				///< 花火の残り
	static constexpr int stone_max = 9;
	int   stone_count = 0;								///< パチンコの石の残り
	float smoke_timer = 0.f;							///< 煙が視線を遮る残り時間 (s)
	std::optional< core::ecs::EntityId > smoke_effect;	///< 出ている煙の見た目

	std::optional< core::ecs::EntityId > carried;		///< 運んでいる、倒れた敵
};

} // namespace blue_sky::ecs
