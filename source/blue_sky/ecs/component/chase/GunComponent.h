#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

namespace blue_sky::ecs
{

/// 敵の銃 : 構える・狙う・連射する、の進み具合（決まりは chase_burst）
struct GunComponent : public core::ecs::Component
{
	bool  is_armed        = true;		///< 銃を持っているか（持たないロボットは、捕まえに行くだけ）
	float react_timer     = 0.f;		///< 気づいてから、構えはじめるまでの残り時間 (s)
	float aim_timer       = 0.f;		///< 狙い続けている時間 (s)。物陰に入られると 0 に戻る
	float lost_aim_time   = 0.f;		///< 構えている途中で、相手が見えなくなってからの時間 (s)
	float shot_hold_timer = 0.f;		///< 撃った後、立ち止まっている残り時間 (s)。この間に隠れられる
	float no_aim_timer    = 0.f;		///< 撃てない角度だったので、構えずに動く残り時間 (s)
	bool  is_aiming       = false;		///< このフレーム、狙っているか
	bool  is_shooting     = false;		///< 弾が届くので、足を止めて撃つ（構える・撃つ・次を構えるまでの間）
	core::math::Vector aim_point;		///< 狙っている所
	core::math::Vector muzzle;			///< 銃口の位置（腕の動きが決める）

	int   burst_left  = 0;				///< 連射で、まだ撃っていない数
	int   burst_hits  = 0;				///< 今の連射で当たった数
	int   burst_blind = 0;				///< 今の連射で、相手が陰に入ってから撃った数
	float burst_timer = 0.f;			///< 次の弾までの時間 (s)

	float recoil       = 0.f;			///< 撃った反動 (1 から 0 へ)
	float bullet_timer = 0.f;			///< 弾の筋を出す残り時間 (s)
	bool  is_wall_hit  = false;			///< 弾が壁や地面に当たった
	core::math::Vector bullet_from, bullet_to;
};

} // namespace blue_sky::ecs
