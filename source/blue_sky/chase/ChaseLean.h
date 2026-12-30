#pragma once

#include <core/math/Vector.h>

#include <algorithm>
#include <cmath>

/**
 * 壁の陰から顔だけを左右に出して覗く動き（追いかけっこ）
 *
 * lean は傾き具合 : -1 が左いっぱい、0 がまっすぐ、+1 が右いっぱい。
 * 体（当たり）は動かさず、目の位置と画面の傾きだけを変える。
 * 敵が見つける・撃つのは体のある所だけなので、体が隠れていれば、覗いても見つからない。
 */
namespace blue_sky::chase_lean
{

constexpr float side        = 0.55f;    ///< 顔が横へ出る長さ (m)
constexpr float drop        = 0.08f;    ///< 傾いた分、顔が下がる長さ (m)
constexpr float tilt        = 0.28f;    ///< 画面の傾き (rad, 約 16 度)
constexpr float time        = 0.18f;    ///< いっぱいまで傾く時間 (s)
constexpr float speed_rate  = 0.55f;    ///< 傾いている間の歩く速さの割合
constexpr float wall_margin = 0.18f;    ///< 顔と壁の間に残すすき間 (m)

/// 傾きを goal へ近づける。limit は、壁に当たらずに傾けられる大きさ (0..1)。超えている分はすぐ戻す
inline float step( float lean, float goal, float limit, float dt )
{
	goal = std::clamp( goal, -limit, limit );
	lean += std::clamp( goal - lean, -dt / time, dt / time );
	return std::clamp( lean, -limit, limit );
}

/// 動きはじめと終わりをなめらかにした傾き（向きは lean と同じ）
inline float ease( float lean )
{
	const float x = std::abs( lean );
	return std::copysign( x * x * ( 3.f - 2.f * x ), lean );
}

/// 体の向き yaw での、目の位置のずれ
inline core::math::Vector offset( float lean, float yaw )
{
	const float x = ease( lean );
	return core::math::Vector( std::cos( yaw ) * side * x, - drop * x * x, - std::sin( yaw ) * side * x );
}

/// 横へ伸ばした線が、長さ length のうち fraction の所で当たったときの、傾けられる大きさ (0..1)
inline float limit_from_hit( float fraction, float length )
{
	const float x = std::clamp( ( fraction * length - wall_margin ) / side, 0.f, 1.f );

	// ease の逆（0..1 で増え続けるので、半分ずつ絞る）
	float low = 0.f, high = 1.f;
	for ( int i = 0; i < 16; ++i )
	{
		const float middle = ( low + high ) * 0.5f;
		( ease( middle ) <= x ? low : high ) = middle;
	}
	return x >= 1.f ? 1.f : low;
}

} // namespace blue_sky::chase_lean
