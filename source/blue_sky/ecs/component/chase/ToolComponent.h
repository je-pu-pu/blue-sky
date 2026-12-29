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

	// 投げる
	core::ecs::EntityId thrown_id = 0;					///< 飛んでいる道具の見た目
	ChaseItem throw_item = ChaseItem::None;
	ChaseItem landed_item = ChaseItem::None;			///< このフレームに落ちた道具（ここで効きはじめる）
	float throw_timer = 0.f;
	core::math::Vector throw_from, throw_to;

	// 双眼鏡
	bool  is_looking = false;							///< のぞいているか
	float binoculars = 0.f;								///< 目に当てた具合 (0..1)
	int   zoom_step = 0;								///< 倍率の段 (0..2)
	float zoom = 3.f;									///< いまの倍率（段の倍率へ、なめらかに近づく）
	float default_fov = 90.f;							///< のぞいていないときの視野 (度)

	// 効いている道具
	static constexpr int umbrella_start = 3;			///< 傘の、開始・やり直しのときの数
	int   umbrella_count = umbrella_start;				///< 傘の残り（空中で開くたびに 1 つ使う）
	float firework_timer = 0.f;							///< 花火が鳴っている残り時間 (s)
	float smoke_timer = 0.f;							///< 煙が視線を遮る残り時間 (s)
	std::optional< core::ecs::EntityId > smoke_effect;	///< 出ている煙の見た目

	std::optional< core::ecs::EntityId > carried;		///< 運んでいる、倒れた敵
};

} // namespace blue_sky::ecs
