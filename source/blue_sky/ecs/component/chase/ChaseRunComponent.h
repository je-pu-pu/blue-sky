#pragma once

#include <blue_sky/ai/EnemyPerception.h>

#include <core/ecs/Component.h>
#include <core/math/Vector.h>
#include <core/type.h>

#include <deque>
#include <optional>
#include <random>
#include <vector>

namespace blue_sky::ecs
{

/// 「盗んで逃げる」1 回の進み具合
struct ChaseRunComponent : public core::ecs::Component
{
	enum class End { None, Caught, Down, Escaped };

	// 品物
	bool  has_item = false;							///< 品物を持っているか
	float item_spin = 0.f;							///< 品物の回転角（目立つように回す）
	float steal_timer = 0.f;						///< 品物が手元へ飛んでくる残り時間 (s)
	bool  is_quiet_escape = false;					///< 前の回は、気づかれずに逃げ切ったか

	// 警報
	bool  is_alarm_raised = false;					///< この回で警報が鳴ったか（鳴ると仕掛けは切れる）
	float alarm_hold_timer = 0.f;					///< 警報に気づいた敵が立ち止まっている残り時間 (s)
	string_t alarm_cause;							///< 何で気づかれたか（警報・敵に見つかった理由のうち新しい方）
	float gate_timer = 0.f;							///< 門が開くまでの残り時間 (s)。0 なら開いている
	bool  is_gate_request = false;					///< 門の開け閉めの頼みごとがあるか（GateSystem が行う）
	bool  wants_gate_closed = false;
	std::vector< bool > gate_closed;
	std::vector< float > gate_shift;				///< 扉の下り具合 (0..1)

	// 終わり方
	End   end = End::None;							///< 1 回の終わりの演出中か（終わると最初の位置へ戻る）
	float end_timer = 0.f;
	core::math::Vector end_position;
	std::size_t attacker = 0;						///< 最後に撃った・捕まえた敵（倒れたとき、そちらを向く）
	string_t caught_text;							///< 捕まった・倒れた理由（ログに出す）

	/// ある瞬間の、自分の視点と敵の様子（巻き戻して見せるための記録。ReplaySystem がためる）
	struct Moment
	{
		struct EnemyPose { core::math::Vector position; float yaw = 0.f; ai::AlertState state = ai::AlertState::Unaware; bool is_down = false; };
		float time = 0.f;
		core::math::Vector eye;
		float yaw = 0.f, pitch = 0.f;
		std::vector< EnemyPose > enemies;			///< ChaseStageComponent::enemies と同順
	};

	/// 気づかれた瞬間。捕まった後に見せ直して、理由を文字なしで伝える。ロボットごとに覚え、捕まえた・撃ち倒した当人の分だけを見せる
	struct Notice
	{
		bool is_valid = false;
		core::math::Vector place;					///< 気づかれたときの、自分の足元
		std::optional< std::size_t > enemy;			///< 気づいた敵。無ければ、仕掛けに触れた
		bool is_heard = false;						///< 見られたのではなく、音を聞かれた
		string_t sound;								///< 聞かれた音・仕掛けの警報（見られたなら空）
		std::vector< Moment > after;				///< 気づかれた瞬間と、そのすぐ後（先頭が、気づかれた瞬間）
	};
	std::vector< Notice > notices;					///< ロボットが、自分の目や耳で気づいた瞬間（ChaseStageComponent::enemies と同順。仲間に知らされただけなら残さない）
	Notice trap_notice;								///< 仕掛けに触れた瞬間
	Notice notice;									///< 見せ直す分（負けたときに、上から選ぶ）
	std::deque< Moment > recent;					///< いまの少し前まで
	float clock = 0.f;								///< 記録の時計 (s)
	std::vector< Moment > rewind;					///< 見せ直すときに、終わりから順にさかのぼる記録（先頭が、気づかれた瞬間）
	bool  is_replaying = false;						///< 見せ直している間か（残り時間は end_timer。時間の割り振りは chase/Replay.h）

	// 表示の残り時間 (s)
	float escaped_timer = 0.f;						///< 「逃げ切った」
	float fade_in_timer = 0.f;						///< 最初の位置へ戻った後、明るくなるまで

	float quiet_timer = 0.f;						///< どちらかの敵がしゃべっていて、もう 1 体の独り言を待たせる残り時間 (s)
	std::mt19937 random{ std::random_device{}() };	///< 弾の散り方・しゃべる間
};

} // namespace blue_sky::ecs
