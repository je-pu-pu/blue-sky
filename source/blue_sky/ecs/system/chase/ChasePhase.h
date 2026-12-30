#pragma once

#include <core/ecs/BaseSystem.h>

namespace blue_sky::ecs::chase_phase
{

/// 追いかけっこの System の優先度（小さい順に動く）。1 フレームの流れは、ここを上から読めば分かる
enum Priority : int
{
	// プレイヤーの操作と、その結果
	INPUT = 100,
	TOOL,
	THROW,					///< やめるための右クリックを、働きかけ（INTERACT）より先に受け取る
	FOCUS,
	INTERACT,
	CLIMB,					///< 跳ぶ操作を、足音（PLAYER_NOISE）と物理より先に受け取る
	RUN,					///< 終わりの演出・やり直し。時間を先に進めてから、この後の System が警報や終わりを始める（始めたフレームには減らさない）
	TRAP,
	PLAYER_NOISE,
	THROWN_ITEM,			///< 投げた花火・煙玉・石が飛び、効く
	TRAIL,					///< 石の飛んだ跡（飛んだ後）
	NOISE_PROP,				///< 空き缶・植木鉢に触れたか、転がる・割れる（体の構えと動きが決まった後）
	ITEM_POWER,				///< 品物が盗まれたら、つながった灯を消す
	BELL,					///< 飛んでいる物が動いた後
	DEBRIS,
	HIDING,
	ESCAPE,
	POSTURE,
	BALANCE,				///< 覗き込みの傾き（POSTURE）に、揺れを足す
	BINOCULARS,
	FALL_VIEW,				///< 視野（BINOCULARS）と傾き（POSTURE・BALANCE）に、落ちる勢いを足す
	BELL_VIEW,				///< 視野と傾きに、鐘の音の波のふるえを足す
	PLAYER_VIEW,
	ZIPLINE,				///< 足音の後に、滑る音で書き換える
	GATE,					///< ここまでに頼まれた、門の開け閉めを行う（物理の前）

	// 物理と、敵の基本の動き（ほかの敵のシーンと同じ System）
	PHYSICS = 200,
	PLAYER_CONTROL,
	PERCEPTION,
	ALERT,
	ALARM_PROPAGATION,
	PATROL,
	PARTICLE_EFFECT,

	// 見た目の動き（終わりの演出の間も動く）
	FOCUS_GLOW = 300,
	STAGE_VISUAL,
	SWAY,					///< 布・段ボールの揺れ
	HELD_ITEM,
	THROW_AIM,				///< 投げる物の落ちる所の光。狙っているスイッチが決まる（ROBOT_BODY の前）
	HIDEOUT_VIEW,			///< 視点が決まった後
	REPLAY,
	ROBOT_BODY,				///< 銃口の位置が決まる（GUN の前）

	// 敵が考えて動く
	ENEMY_FOOTING = 400,	///< 足元の位置が決まる
	ENEMY_SENSE,
	ENEMY_SEARCH,
	ENEMY_PURSUIT,
	SENTRY,
	ENEMY_FOOTSTEP,
	ENEMY_VOICE,			///< 警戒の状態の変わり目を調べる（状態を変える System の後）
	ENEMY_MOTOR,			///< 追ってくる音が鳴りはじめた後

	// けが・射撃・捕まる
	FALL_DAMAGE = 500,
	HEALTH_TIMER,
	GUN,
	HEALTH,
	PLAYER_SPEED,
	CATCH,

	SOUND_MUFFLE = 599,		///< これから鳴らす音が、障害物の向こうか調べる
	SOUND = 600,			///< ここまでに頼まれた音を鳴らす

	// 描く（重ねる順）
	SUN_SHADOW = core::ecs::RENDER_PRIORITY,	///< 影の絵。物を描く前に作る
	RENDER,
	STYLE,					///< 手描き風の表現を掛ける。煙・灯・文字は、この後にそのまま重ねる
	HALO_RENDER,			///< 光っている物のにじみ。画面の深度を読む。煙には隠れる
	PARTICLE_EFFECT_RENDER,	///< 画面の深度を読むので、ほかの物をすべて描いた後
	TRAIL_RENDER,
	BELL_RENDER,			///< 鐘から広がる音の波
	ROBOT_LIGHT,
	FOCUS_OUTLINE,
	HUD,
};

} // namespace blue_sky::ecs::chase_phase
