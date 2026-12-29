#pragma once

#include <core/math/Vector.h>

#include <algorithm>
#include <cmath>

/**
 * 敵が跳ぶ・飛び降りるときの弧
 *
 * 屋根から地面へ飛び降りる、屋根から屋根へ跳び移る動きを、かかる時間と、途中の位置で表す。
 */
namespace blue_sky::ai::jump_arc
{

constexpr float gravity  = 14.f;    ///< 落ちる加速度 (m/s^2)
constexpr float speed    = 5.f;     ///< 水平に進む速さの上限 (m/s)
constexpr float lift     = 4.4f;    ///< 踏み切りの上向きの速さの下限 (m/s)。屋根の縁に引っかからない高さまで上がる

/// 跳んでいる時間 (s)
inline float duration( const core::math::Vector& from, const core::math::Vector& to )
{
	const float drop = ( std::max )( 0.f, from.y() - to.y() );
	return ( std::max )( std::hypot( to.x() - from.x(), to.z() - from.z() ) / speed, ( lift + std::sqrt( lift * lift + 2.f * gravity * drop ) ) / gravity );
}

/// 跳びはじめてから time 秒後の位置
inline core::math::Vector position( const core::math::Vector& from, const core::math::Vector& to, float time )
{
	const float total = duration( from, to );
	const float t = std::clamp( time, 0.f, total );
	const float rise = ( to.y() - from.y() ) / total + gravity * total * 0.5f;
	return core::math::Vector(
		from.x() + ( to.x() - from.x() ) * t / total,
		from.y() + rise * t - gravity * t * t * 0.5f,
		from.z() + ( to.z() - from.z() ) * t / total );
}

} // namespace blue_sky::ai::jump_arc
