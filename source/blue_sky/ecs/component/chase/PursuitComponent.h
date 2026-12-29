#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>
#include <core/type.h>

#include <cstdint>
#include <optional>
#include <vector>

namespace blue_sky::ecs
{

/// 敵が相手について知っていることと、追う・探す・あきらめるの進み具合
struct PursuitComponent : public core::ecs::Component
{
	static constexpr float chase_memory = 4.5f;		///< 自分で見つけた相手は、見えなくなっても、この間は赤いまま追う (s)
	static constexpr float guess_time = 0.8f;		///< 見えなくなってすぐの間は、どちらへ逃げたかが分かる（角を曲がっただけでは、まけない）(s)
	static constexpr float stand_off = 1.f;			///< つかむときに、体の中心どうしが近づく限り (m。手は 1.3m まで届く)
	static constexpr float peek_radius = 5.f;		///< 最後に見聞きした所から、この近さの隠れ場所だけを、調べに行く (m)
	static constexpr float lost_time = 2.5f;		///< 最後に見た所に着いてから、「見失った」と言うまで探す時間 (s)

	// ロボットの種類で変わる
	float chase_speed = 4.3f;						///< 追う速さ (m/s)
	float catch_radius = 1.3f;						///< 手が届く距離 (m)
	float reach_time = 0.55f;						///< 手が届いてから、つかむまでの時間 (s)
	float view_distance = 18.f;						///< ふだん見える距離 (m)
	float alert_view_rate = 1.f;					///< 警戒している間、見える距離が何倍になるか
	float wary_time = 0.f;							///< 倒れた仲間を見つけた後、調べ終えても警戒し続ける時間 (s)。0 なら、すぐ忘れる

	core::math::Vector home;						///< やり直しで戻す位置
	std::vector< core::math::Vector > route;		///< ふだん歩いて回る所（見張りなら空）
	int   prev_state = 0;							///< 前のフレームの警戒の状態（ai::AlertState）

	// 知っていること
	float since_detected = 100.f;					///< 相手を最後に見た・聞いてからの時間 (s)
	core::math::Vector known_position;				///< 最後に知った相手の位置
	string_t cause;									///< 最後に気づいた理由
	string_t cause_sound;							///< 音で気づいたなら、その音の名前。見て気づいたなら空
	bool  is_roof_seen = false;						///< このフレーム、地上から屋根の上の相手が見えているか
	float notice_timer = 0.f;						///< あやしんで、こちらを見つめている時間 (s)。猶予（chase_run::get_notice_time）を過ぎると、見つかる
	float empty_time = 0.f;							///< 品物の無い台を見ている時間 (s)
	bool  has_sensed = false;						///< 最後に知ったのは、自分で見聞きしたからか（警報や仲間の声で知らされただけなら false）
	bool  has_called_out = false;					///< 「見つけた！」と言ってから、まだ「見失った」と言っていない
	float unsensed_time = 100.f;					///< 自分の目や耳でとらえていない時間 (s)
	bool  was_chasing = false;						///< 気づいてから、追いかけたか（あきらめるときの言葉が変わる）

	/// ついさっき（time 秒以内に）、相手の姿を見たか。音を聞いただけなら false
	bool has_just_seen( float time ) const { return since_detected < time && has_sensed && cause_sound.empty(); }

	float wary_timer = 0.f;							///< 警戒し続ける残り時間 (s)。倒れた仲間を見つけると始まり、探し終えてから減る
	bool is_wary() const { return wary_timer > 0.f; }

	// 倒れている間
	bool  has_found_body = false;					///< たった今、倒れている仲間に気づいた（EnemyVoiceSystem が、声を上げて戻す）
	bool  is_body_found = false;					///< 倒れているのを、もう 1 体に気づかれた（気づくのは、倒れるたびに 1 回だけ）

	std::optional< std::size_t > stashed;			///< 押し込まれている隠れ場所。中にいる間は、ほかの敵に見つからない

	float reach_timer = 0.f;						///< 手が届いて、腕を伸ばしている時間 (s)

	// 最後に知った所へ向かう
	core::math::Vector reach_position;				///< 歩いて行けるかを調べた位置
	bool  is_reachable = false;						///< known_position まで歩いて行けるか
	std::optional< core::math::Vector > climb_goal;	///< 相手が階段や板の途中にいるとき、そこを通り抜けるために向かう端
	bool  has_arrived = false;						///< 最後に見た所に着いたか。着くまでは、あきらめない
	float approach_time = 0.f;						///< 向かっている時間 (s)
	float stuck_time = 0.f;							///< 進めずにいる時間 (s)

	// まわりを探す
	float search_time = 0.f;						///< 探し続けている時間 (s)
	float look_timer = 0.f;							///< 探す所に着いて、見回している時間 (s)
	std::vector< std::size_t > searched;			///< もう見た所（見る所の番号）
	std::size_t peek = SIZE_MAX;					///< 前まで調べに行っている隠れ場所（無ければ SIZE_MAX）

	// 赤い（見つけて追っている）間に、進めずにいるかを測る
	core::math::Vector stall_position;
	float stall_time = 0.f;							///< stall_position から離れられずにいる時間 (s)
	bool  is_stall_logged = false;
};

} // namespace blue_sky::ecs
