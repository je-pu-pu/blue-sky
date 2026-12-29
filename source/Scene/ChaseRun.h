#pragma once

#include <algorithm>

/**
 * 走る（追いかけっこ）
 *
 * ふだんは静かに歩き、キーを押している間だけ走る。続けて走ると息が切れ、少し歩かないと、また走れない。
 */
namespace blue_sky::chase_run
{

// しゃがむ（左 Ctrl で切り替え）。遊んで調整するときは、この 2 つを変える
constexpr float crouch_speed      = 1.f;    ///< しゃがんで歩く速さ (m/s)。立って歩く速さの 3 分の 1
constexpr float crouch_visibility = 0.5f;   ///< しゃがんでいるときに、敵から見える距離と、気づかれる速さの割合

constexpr float walk_speed      = 3.f;     ///< 歩く速さ (m/s)
constexpr float run_speed       = 5.f;     ///< 走る速さ (m/s)。追ってくる敵より少し速い
constexpr float loaded_speed    = 4.7f;    ///< 品物を持って走る速さ (m/s)
constexpr float chaser_speed    = 4.3f;    ///< 追ってくる敵の速さ (m/s)。走る速さを変えたら、これも同じ割合で変える
constexpr float wary_chaser_speed = 3.9f;  ///< 撃った後、用心して追ってくる敵の速さ (m/s)
constexpr float run_time        = 6.f;     ///< 続けて走れる時間 (s)
constexpr float rest_time       = 5.f;     ///< 息が切れてから、すっかり戻るまでの時間 (s)。立ち止まると、もっと早い
constexpr float ready_breath    = 0.4f;    ///< 息が切れた後、また走れるようになる息の量
constexpr float panting_breath  = 0.45f;   ///< これより減ると、息の音が聞こえはじめる

struct Stamina
{
	float breath = 1.f;           ///< 残っている息 (0..1)
	bool  is_exhausted = false;   ///< 息が切れて、まだ走れないか
	bool  is_running = false;

	/// wants_run : キーを押していて、姿勢と向きの条件もそろっている
	void update( bool wants_run, bool is_moving, float dt )
	{
		is_running = wants_run && ! is_exhausted;
		breath = std::clamp( breath + ( is_running ? - dt / run_time : dt / rest_time * ( is_moving ? 1.f : 1.6f ) ), 0.f, 1.f );

		if ( breath <= 0.f )                { is_exhausted = true; is_running = false; }
		else if ( breath >= ready_breath )  { is_exhausted = false; }
	}
};

} // namespace blue_sky::chase_run
