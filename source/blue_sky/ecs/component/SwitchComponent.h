#pragma once

#include <core/ecs/Component.h>
#include <core/type.h>

#include <vector>

namespace blue_sky::ecs
{

/**
 * スイッチ（入・切・壊れた の状態。入・切になったときのステージの動きは StageActionComponent）
 *
 * 以前の BaseSwitch・Switch・AreaSwitch クラスの代わり。状態を変えるのは SwitchSystem（音・アニメーションも鳴らす）で、
 * 使う側（当たりの決まり・ステージ・スクリプト）は requests に頼みごとを足すだけ。
 * 触れた物体の間引き（0.5 秒）は ContactCacheComponent が持つ。
 *
 * - 通常のスイッチ（"switch"）: 硬い箱。プレイヤーと速く飛ぶ石で入・切が変わり、アニメーションと音がある
 * - 空間スイッチ（ステージの area-switch 行）: すり抜ける箱。プレイヤーだけで変わり、アニメーションと音は無い
 */
struct SwitchComponent : public core::ecs::Component
{
	enum class State { OFF = 0, ON, BROKEN };

	/// 頼みごと（SwitchSystem が次に動くときに、足した順に行う）
	enum class Request
	{
		TOGGLE,			///< 入・切を切り替え、イベント（"turn-on"・"turn-off"）を起こす
		TURN_ON,		///< 入にする（イベントは起こさない）
		TURN_OFF,		///< 切にする（同上）
		BREAK,			///< 壊す（同上。以後は切り替わらない）
	};

	State			state = State::OFF;

	std::vector< Request >	requests;		///< まだ行っていない頼みごと（やり直すと捨てる）

	bool			is_switched_by_stone = true;	///< 石で入・切が変わるか（空間スイッチは変わらない。以前の AreaSwitch::on_collide_with( Stone* ) が空）
	bool			has_feedback = true;			///< 入・切・壊れたでアニメーションと音を鳴らすか（以前の Switch の on_turn_on など。空間スイッチは鳴らさない）
};

} // namespace blue_sky::ecs
