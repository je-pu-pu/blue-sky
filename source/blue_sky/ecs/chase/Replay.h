#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

/// 捕まった後に、気づかれた瞬間まで巻き戻して見せるときの決まり（時間の割り振りと、視点）
///
/// 自分の姿は出さず、自分の目のまま見せる
/// 巻き戻す → 止まる → 視線が原因の方へ引かれる → 見られた : ロボットの赤い光が届く ／ 音 : 輪が広がり、届いたロボットがこちらを向く
namespace blue_sky::ecs::replay
{

constexpr float sample_interval = 1.f / 30.f;    ///< 記録する間隔 (s)
constexpr float keep_time = 2.f;                 ///< 気づかれた後と、捕まる前を、それぞれ覚えておく長さ (s)
constexpr float rewind_time = 1.1f;              ///< 巻き戻す長さ (s)
constexpr float turn_time = 0.45f;               ///< 視線が原因の方へ引かれる長さ (s)
constexpr float ring_time = 0.9f;                ///< 音の輪が、ロボットへ届くまで (s)
constexpr float light_time = 0.45f;              ///< 赤い光が、画面いっぱいに広がるまで (s)
constexpr float hold_time = 1.3f;                ///< その後、見せておく長さ (s)

/// いまの様子
ChaseRunComponent::Moment get_moment( const chase::Game& game );

/// 記録をつなげて、さかのぼる列を作る（先頭が気づかれた瞬間、末尾が終わりの直前）
std::vector< ChaseRunComponent::Moment > join( const ChaseRunComponent& run );

/// 見せ直す全体の長さと、始まってからの時間 (s)
float get_total_time( const ChaseRunComponent& run );
float get_time( const ChaseRunComponent& run );

/// 原因が分かる時刻 (s) : 見られたなら光が出はじめる時、音なら輪が届いた時、仕掛けなら視線が向いた時
float get_reveal_time( const ChaseRunComponent& run );

/// 時刻 time の様子（巻き戻した後は、気づかれた瞬間のまま）
ChaseRunComponent::Moment get_moment_at( const ChaseRunComponent& run, float time );

/// ロボットの目（赤い光の出る所）
core::math::Vector get_robot_eye( const ChaseRunComponent::Moment::EnemyPose& pose );

/// 広がる輪の半径 (m)。まだ広がっていなければ 0
float get_ring_radius( const ChaseRunComponent& run, float time );

struct View { core::math::Vector eye; float yaw, pitch, fov; };
View get_view( const ChaseRunComponent& run, float time, float default_fov );

} // namespace blue_sky::ecs::replay
