#pragma once

#include <core/math/Vector.h>

#include <algorithm>

/**
 * 敵の連射（追いかけっこ）
 *
 * 構え終わると、続けて何発も撃つ。はじめは相手の手前の地面に当たり、だんだん体へ寄っていく。
 * 狙いが追う速さは走る速さより遅いので、走って横へ抜けるか、陰に入れば、残りの弾は当たらない。
 */
namespace blue_sky::chase_burst
{

// 遊んで調整するときは、この 4 つを変える
constexpr int   rounds      = 12;       ///< 1 回に続けて撃つ数
constexpr float interval    = 0.08f;    ///< 撃つ間隔 (s)。1 分に 750 発の速さ
constexpr float damage      = 8.f;      ///< 1 発の強さ（体力は 100）
constexpr float track_speed = 3.6f;     ///< 狙いが相手を追う速さ (m/s)。歩き（3）より速く、走り（5）より遅い

constexpr float hit_radius   = 0.4f;    ///< 狙いが体からこの距離に入ると、当たり得る (m)
constexpr int   blind_rounds = 4;       ///< 相手が陰に入った後も、撃ち続ける数
constexpr int   heavy_hits   = 3;       ///< 1 回の連射でこれだけ当たると、足が鈍る
constexpr float arm_time     = 1.3f;    ///< 構えはじめてから、銃を持つ腕がこちらを向ききるまでの時間 (s)

/// 撃ちはじめに狙う所 : 相手の手前の地面
inline core::math::Vector get_first_aim( const core::math::Vector& gun, const core::math::Vector& target )
{
	core::math::Vector back = gun - target;
	back.set_y( 0.f );
	const float length = ( std::max )( 0.001f, back.length() );
	return target + back * ( ( std::min )( 1.2f, length * 0.4f ) / length ) - core::math::Vector( 0.f, 0.9f, 0.f );
}

/// 狙いを相手へ寄せる
inline core::math::Vector track( const core::math::Vector& aim, const core::math::Vector& target, float dt )
{
	const core::math::Vector to = target - aim;
	const float length = to.length();
	return length <= track_speed * dt ? target : aim + to * ( track_speed * dt / length );
}

/// 狙いが体に合っているときに当たる割合。遠いほど外れる : 5m までは 95%、18m で 40%
inline float get_hit_rate( float distance )
{
	return std::clamp( 0.95f - ( distance - 5.f ) * ( 0.55f / 13.f ), 0.4f, 0.95f );
}

} // namespace blue_sky::chase_burst
