#pragma once

#include <core/ecs/Component.h>
#include <core/type.h>

namespace blue_sky::ecs
{

/**
 * プレイヤーの操作でシーンのカメラとやり取りする値（カメラ・画面はシーンが持ち、Entity ではない）
 *
 * シーンが view を書く → PlayerInputSystem が操作して result を書く → シーンが result に従ってカメラ・画面を動かす
 */
struct PlayerControlComponent : public core::ecs::Component
{
	/// 操作に使うカメラの様子（シーンが書く）
	struct View
	{
		float_t			camera_rotate_x = 0.f;					///< カメラの上下の向き（度。マウスの縦の移動を足した後。正なら見下ろす）
		core::Vector	camera_front = core::Vector::Forward;	///< カメラの前（ロケット・石を投げる向き）
		float_t			rotation_speed_rate = 1.f;				///< 視野の広さの割合（ズーム中はマウスで向きを変える速さが遅くなる）
		float_t			mouse_rotation_speed = 90.f;			///< マウスの移動量 1 あたりの向きの変化（度）
		bool			is_mouse_look = true;					///< マウスで上下を見るか（ヘッドマウントディスプレイが無い）
	};

	/// 操作の結果、シーンがカメラ・画面に行うこと（PlayerInputSystem が毎回書き直す）
	struct Result
	{
		bool			is_dead = false;			///< プレイヤーが死んでいた（操作しなかった）
		bool			restart_requested = false;	///< 死んでいる間に A が押された（シーンがやり直す）
		bool			scope_started = false;		///< 望遠鏡をのぞき始めた（カメラの視野を狭める）
		int				scope_wheel = 0;			///< 望遠鏡をのぞいている間のホイール（カメラの視野を変える）
		bool			reset_fov = false;			///< 望遠鏡をのぞいていない（カメラの視野を戻す）
	};

	View	view;
	Result	result;
};

} // namespace blue_sky::ecs
