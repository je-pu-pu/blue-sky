#pragma once

#include <algorithm>

/**
 * 走る（追いかけっこ）
 *
 * ふだんは静かに歩き、キーを押している間だけ走る。続けて走ると息が切れ、少し歩かないと、また走れない。
 */
namespace blue_sky::chase_run
{

// しゃがむ（左 Ctrl で切り替え）
constexpr float crouch_speed      = 1.f;    ///< しゃがんで歩く速さ (m/s)。立って歩く速さの 3 分の 1

constexpr float walk_speed      = 3.f;     ///< 歩く速さ (m/s)
constexpr float hurt_speed      = 1.7f;    ///< けがをしているときの歩く速さ (m/s)。走れない
constexpr float deep_speed      = 0.6f;    ///< 深手を負っているときの歩く速さ (m/s)。しゃがんで歩くより遅い
constexpr float run_start_speed = 3.8f;    ///< 走り出しの速さ (m/s)。追ってくる敵より遅い
constexpr float run_up_time     = 2.5f;    ///< 走り出してから、いちばん速くなるまでの時間 (s)
constexpr float run_down_time   = 0.5f;    ///< 走るのをやめて、勢いがなくなるまでの時間 (s)
constexpr float run_speed       = 5.f;     ///< 走り続けたときの、いちばん速い速さ (m/s)。追ってくる敵より少し速い
constexpr float loaded_speed    = 4.7f;    ///< 品物を持って走る速さ (m/s)
constexpr float chaser_speed    = 4.3f;    ///< 追ってくる敵の速さ (m/s)。走る速さを変えたら、これも同じ割合で変える
constexpr float catcher_speed   = 4.6f;    ///< 銃を持たないロボットの追う速さ (m/s)。撃たない代わりに少し速い。走り続ければ離せる
constexpr float run_time        = 6.f;     ///< 続けて走れる時間 (s)
constexpr float rest_time       = 5.f;     ///< 息が切れてから、すっかり戻るまでの時間 (s)。立ち止まると、もっと早い
constexpr float ready_breath    = 0.4f;    ///< 息が切れた後、また走れるようになる息の量
constexpr float panting_breath  = 0.45f;   ///< これより減ると、息の音が聞こえはじめる

/// 動きによる、敵からの見つかりやすさ
struct Exposure
{
	float range;    ///< 見える距離の割合（敵の見る距離 18m に掛ける）
	float gain;     ///< 気づかれる速さの割合
};

// 遊んで調整するときは、この表を変える
constexpr Exposure crouch_still = { 0.40f, 0.5f };    ///< しゃがんで止まっている : 約 7m
constexpr Exposure crouch_walk  = { 0.60f, 0.6f };    ///< しゃがんで歩く : 約 11m
constexpr Exposure stand_still  = { 0.75f, 0.8f };    ///< 立って止まっている : 約 14m
constexpr Exposure stand_walk   = { 1.50f, 1.0f };    ///< 歩く : 27m
constexpr Exposure stand_run    = { 2.40f, 1.6f };    ///< 走る : 約 43m

constexpr Exposure get_exposure( bool is_crouched, bool is_moving, bool is_running )
{
	if ( is_crouched ) { return is_moving ? crouch_walk : crouch_still; }
	return ! is_moving ? stand_still : is_running ? stand_run : stand_walk;
}

/// 遠いほど、気づかれるのが遅い。distance_rate : 見える距離のぎりぎりを 1 とした遠さ
constexpr float get_distance_gain( float distance_rate ) { return 1.3f - 0.8f * std::clamp( distance_rate, 0.f, 1.f ); }

/// 気づきかけた敵が、足を止めてこちらを見つめ、見つけたと決めるまでの猶予 (s)。この間に隠れれば、見つからない
constexpr float notice_time_near = 0.8f;    ///< 3m より近い
constexpr float notice_time_far  = 1.6f;    ///< 12m より遠い
constexpr float notice_time_gate = 0.2f;    ///< 門番の 3m より近い（目の前は通さない。遠くからなら、ほかのロボットと同じ）
constexpr float notice_level     = 0.5f;    ///< 猶予の間に、気づきが溜まる限り（探しに来るより手前）
constexpr float wary_notice_rate = 0.5f;    ///< 倒れた仲間を見つけて警戒している敵は、猶予が半分になる
constexpr float get_notice_time( float distance, bool is_gatekeeper )
{
	const float near_time = is_gatekeeper ? notice_time_gate : notice_time_near;
	return near_time + ( notice_time_far - near_time ) * std::clamp( ( distance - 3.f ) / 9.f, 0.f, 1.f );
}

struct Stamina
{
	float breath = 1.f;           ///< 残っている息 (0..1)
	bool  is_exhausted = false;   ///< 息が切れて、まだ走れないか
	bool  is_running = false;
	float momentum = 0.f;         ///< 走り続けてついた勢い (0..1)

	/// wants_run : キーを押していて、姿勢と向きの条件もそろっている
	void update( bool wants_run, bool is_moving, float dt )
	{
		is_running = wants_run && ! is_exhausted;
		breath = std::clamp( breath + ( is_running ? - dt / run_time : dt / rest_time * ( is_moving ? 1.f : 1.6f ) ), 0.f, 1.f );

		if ( breath <= 0.f )                { is_exhausted = true; is_running = false; }
		else if ( breath >= ready_breath )  { is_exhausted = false; }

		momentum = std::clamp( momentum + ( is_running && is_moving ? dt / run_up_time : - dt / run_down_time ), 0.f, 1.f );
	}

	/// いまの走る速さ (m/s)。top : 走り続けたときの速さ
	float get_speed( float top ) const { return run_start_speed + ( top - run_start_speed ) * momentum; }
};

} // namespace blue_sky::chase_run
