#pragma once

#include <blue_sky/chase/ChaseRun.h>

#include <core/ecs/Component.h>
#include <core/math/Vector.h>
#include <core/type.h>

namespace blue_sky::ecs
{

/// 自分の体の構え : 走る・しゃがむ・覗き込む と、足の下の物
struct PostureComponent : public core::ecs::Component
{
	// 走る
	chase_run::Stamina stamina;			///< 走れる息の残り。走っているかも、ここで決まる
	float breath_timer = 0.f;			///< 次の息の音までの時間 (s)
	int   breath_count = 0;
	bool  is_moving = false;

	// しゃがむ
	bool  wants_crouch = false;			///< 左 Ctrl で切り替えた、しゃがんでいたいか
	bool  is_crouched = false;			///< しゃがんでいるか（体の当たりも低い）
	float crouch = 0.f;					///< 目の下がり具合 (0 : 立つ .. 1 : しゃがむ)

	// 覗き込む
	float lean = 0.f;					///< 傾き (-1 : 左 .. +1 : 右)。chase_lean を見る

	// 足の下
	core::math::Vector prev_position;	///< 前のフレームの位置
	bool  is_on_plank = false;			///< 板の上にいるか（遅くなり、きしむ）
	float rise_limit = 0.f;				///< いま許す上向きの速さ (m/s)。屋根の縁に走って当たったとき、跳ね上がらないようにする
	float roof_noise_radius = 0.f;		///< 屋根の上で動いた音が届く水平の距離 (m)。0 なら音は無い
	string_t noise_sound;				///< その音の名前
	string_t noise_cause;				///< いま出している音の、気づかれた理由の文

	// 足音（進んだ距離で鳴らす）
	float foot_distance = 0.f;			///< 前の足音から進んだ距離 (m)
	int   foot_count = 0;
	float floor_step = 0.f;				///< 板の上で、次にきしむまでの距離 (m)

	/// 目の高さ (m)
	float get_eye_height() const { return 1.5f - 0.7f * crouch * crouch * ( 3.f - 2.f * crouch ); }
	/// 胸の高さ (m)。敵はここを狙う
	float get_chest_height() const { return is_crouched ? 0.5f : 1.f; }
};

} // namespace blue_sky::ecs
