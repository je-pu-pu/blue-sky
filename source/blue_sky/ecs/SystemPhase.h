#pragma once

namespace blue_sky::ecs::system_phase
{

/**
 * 本編の System の優先度（小さい順に動く）。1 フレームの段階の順でもある
 *
 * 本編のシーンは、段階の間に System でない仕事（物理を進める・カメラ・ゴールの判定）を挟むので、
 * ObjectUpdater が EntityManager::update( 最初, 最後 ) で段階ごとに動かす。
 * ほかの ECS のシーンの System（優先度 0 〜 1100）と重ならないように 10000 から始める
 */
enum Priority : int
{
	// 入力（プレイヤーを操作できる間だけ）
	PLAYER_INPUT = 10000,

	// 物理を進める前
	PLAYER = 10100,			///< ほかの物体より先に
	BALLOON,
	GIRL,
	ROBOT,					///< アニメーションを変えるので、アニメーションを進める前に
	ANIMATION,
	TRANSLATION,
	CONTACT_CACHE,			///< 当たりを調べる前に覚えを減らす
	SPIN,
	MOVE_TO_TARGET,

	// 物理を進めた後
	PHYSICS_SYNC = 10200,

	// 当たり（プレイヤー →（シーンがゴールを調べる）→ 全部 → 起きたことを片付ける）
	PLAYER_CONTACT = 10300,
	CONTACT = 10400,
	SWITCH,
	SOUND,					///< ここまでに頼まれた音を鳴らす

	// 仕上げ（プレイヤーの位置が決まった後）
	HELD_BALLOON = 10500,
};

constexpr int LogicFirst = PLAYER;
constexpr int LogicLast = MOVE_TO_TARGET;

} // namespace blue_sky::ecs::system_phase
