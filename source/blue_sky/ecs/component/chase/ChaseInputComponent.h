#pragma once

#include <core/ecs/Component.h>

namespace blue_sky::ecs
{

/// 道具（並びは、ホイールと数字キーで選ぶ順）
enum class ChaseItem { None, Firework, Smoke, Umbrella, Binoculars, Can, Slingshot, Max };

/// このフレームの操作（マウスだけで、道具の選択・使用・物への働きかけができる）
struct ChaseInputComponent : public core::ecs::Component
{
	struct Input
	{
		int  wheel = 0;             ///< ホイール（+ : 奥 / - : 手前）
		int  number = -1;           ///< 数字キーで選んだ枠（0 始まり。無ければ -1）
		bool use = false;           ///< 左クリックした（選んでいる道具を使う）
		bool use_held = false;      ///< 左ボタンを押している（投げる力をためる・パチンコを引く。傘には使わない : 着地まで開いたままになる）
		bool interact = false;      ///< 右クリックした（見ている物に働きかける）
		bool run = false;           ///< 走る（左 Shift。押している間だけ）
		bool forward = false;       ///< 前（斜め前も）へ進もうとしている
		bool crouch = false;        ///< しゃがむ・立つを切り替えた（左 Ctrl を押した）
		bool jump     = false;		///< 跳ぶ
		int  lean = 0;              ///< 覗く向き（Q : 左 -1、E : 右 +1。押している間だけ）
	};

	Input input;
};

} // namespace blue_sky::ecs
