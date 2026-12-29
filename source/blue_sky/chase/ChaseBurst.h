#pragma once

#include <core/math/Vector.h>

#include <algorithm>

/**
 * 敵の連射（追いかけっこ）
 *
 * 構え終わると、続けて何発も撃つ。手前の地面をかすめた 1 発の後は、体を捉え続ける。
 * 狙いが追う速さは走る速さより速いので、開けた所を走っても逃げられない。構えている間に、陰へ入るしかない。
 * 陰に入らずに 1 回分を浴びると、深手を負う（倒れはしない）。
 */
namespace blue_sky::chase_burst
{

// 遊んで調整するときは、この 4 つを変える
constexpr int   rounds      = 12;       ///< 1 回に続けて撃つ数
constexpr float interval    = 0.08f;    ///< 撃つ間隔 (s)。1 分に 750 発の速さ
constexpr float damage      = 6.f;      ///< 1 発の強さ（体力は 100）
constexpr float track_speed = 8.f;      ///< 狙いが相手を追う速さ (m/s)。走り（5）より速い

constexpr float hit_radius   = 0.4f;    ///< 狙いが体からこの距離に入ると、当たり得る (m)
constexpr int   blind_rounds = 4;       ///< 相手が陰に入った後も、撃ち続ける数
constexpr float arm_time     = 1.3f;    ///< 構えはじめてから、銃を持つ腕がこちらを向ききるまでの時間 (s)

/// 撃ちはじめに狙う所 : 相手の手前の地面
inline core::math::Vector get_first_aim( const core::math::Vector& gun, const core::math::Vector& target )
{
	core::math::Vector back = gun - target;
	back.set_y( 0.f );
	const float length = ( std::max )( 0.001f, back.length() );
	return target + back * ( ( std::min )( 0.6f, length * 0.3f ) / length ) - core::math::Vector( 0.f, 0.5f, 0.f );
}

/// 狙いを相手へ寄せる
inline core::math::Vector track( const core::math::Vector& aim, const core::math::Vector& target, float dt )
{
	const core::math::Vector to = target - aim;
	const float length = to.length();
	return length <= track_speed * dt ? target : aim + to * ( track_speed * dt / length );
}

/// 狙いが体に合っているときに当たる割合。遠いほど外れる : 8m までは 97%、20m で 75%
inline float get_hit_rate( float distance )
{
	return std::clamp( 0.97f - ( distance - 8.f ) * ( 0.22f / 12.f ), 0.75f, 0.97f );
}

} // namespace blue_sky::chase_burst
