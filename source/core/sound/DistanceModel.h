#pragma once

#include <algorithm>

namespace core::sound
{

/**
 * 音の届き方 : 離れると、どう小さくなり、どこで消えるか
 *
 * 音を鳴らす物ではなく、音そのものの性質なので、読み込むときに 1 回だけ決める（SoundManager::load_3d_sound）。
 * 何も決めない音は、2m から 45m まで、まっすぐに小さくなる
 */
struct DistanceModel
{
	float full = 2.f;			///< ここまでは元の大きさ (m)
	float silent = 45.f;		///< ここで消える (m)
	float air = 0.f;			///< 消える所での、離れた分のこもり (0..1)。壁の向こうのこもりとは別に重ねる
	bool is_natural = false;	///< 現実のように、距離が 2 倍になるたびに半分にするか（false なら、まっすぐ小さくする）

	bool operator == ( const DistanceModel& ) const = default;

	/// 大きさ (0..1)
	float get_gain( float distance ) const
	{
		if ( distance <= full ) { return 1.f; }
		if ( distance >= silent ) { return 0.f; }
		if ( ! is_natural ) { return ( silent - distance ) / ( silent - full ); }

		// 現実の減り方では無音にならないので、消える手前の 4 分の 1 で、なめらかに無音へつなぐ
		return full / distance * ( std::min )( 1.f, ( silent - distance ) / ( silent * 0.25f ) );
	}

	/// 離れた分のこもり (0..1)
	float get_air_muffle( float distance ) const { return silent > full ? air * std::clamp( ( distance - full ) / ( silent - full ), 0.f, 1.f ) : 0.f; }
};

} // namespace core::sound
