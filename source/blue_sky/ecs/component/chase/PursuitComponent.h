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
	core::math::Vector home;						///< やり直しで戻す位置
	std::vector< core::math::Vector > route;		///< ふだん歩いて回る所（見張りなら空）
	int   prev_state = 0;							///< 前のフレームの警戒の状態（ai::AlertState）

	// 知っていること
	float since_detected = 100.f;					///< 相手を最後に見た・聞いてからの時間 (s)
	core::math::Vector known_position;				///< 最後に知った相手の位置
	string_t cause;									///< 最後に気づいた理由
	string_t cause_sound;							///< 音で気づいたなら、その音の名前。見て気づいたなら空
	bool  is_roof_seen = false;						///< このフレーム、地上から屋根の上の相手が見えているか
	float empty_time = 0.f;							///< 品物の無い台を見ている時間 (s)
	bool  was_chasing = false;						///< 気づいてから、追いかけたか（あきらめるときの言葉が変わる）

	// 倒れている間
	float down_timer = 0.f;							///< 倒されてからの時間 (s)
	bool  is_body_found = false;					///< 倒れているのを、もう 1 体に気づかれた（気づくのは、倒れるたびに 1 回だけ）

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
	std::size_t peek = SIZE_MAX;					///< のぞきに行っている隠れ場所（無ければ SIZE_MAX）

	// 赤い（見つけて追っている）間に、進めずにいるかを測る
	core::math::Vector stall_position;
	float stall_time = 0.f;							///< stall_position から離れられずにいる時間 (s)
	bool  is_stall_logged = false;
};

} // namespace blue_sky::ecs
