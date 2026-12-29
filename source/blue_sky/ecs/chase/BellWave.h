#pragma once

#include <blue_sky/ecs/component/chase/BellComponent.h>

#include <algorithm>
#include <cmath>

/// 鐘の音の波 : 鳴るたびに、鐘から広がる。揺れ・音・波・視界のふるえを、同じ時刻にそろえる
namespace blue_sky::ecs::bell_wave
{

constexpr float speed = 26.f;                               ///< 波の広がる速さ (m/s)。目で追えるように、本当の音より遅い
constexpr float toll_levels[] = { 1.f, 0.62f, 0.36f };      ///< 1 回当てると、振れるたびに鳴る強さ
constexpr int   toll_count = 3;

/// 敵に聞こえる距離 (m)。波はここまで広がる
inline float get_reach( const BellComponent& bell ) { return bell.loudness * 10.f; }

/// toll 回目に鳴ってからの時間 (s)。まだなら負
inline float get_age( const BellComponent& bell, int toll ) { return bell.ring_age - bell.period * static_cast< float >( toll ); }

/// 波の強さ (0..1)。広がるほど弱く、聞こえる距離の端で消える
inline float get_strength( const BellComponent& bell, int toll, float distance ) { return toll_levels[ toll ] * std::clamp( 1.f - distance / get_reach( bell ), 0.f, 1.f ); }

/// distance だけ離れた所で、いま波から受けている揺さぶり (0..1)。波が届いた瞬間に強く、すぐに静まる
inline float get_shake( const BellComponent& bell, float distance )
{
	float shake = 0.f;
	for ( int i = 0; i < toll_count; ++i )
	{
		const float since = get_age( bell, i ) - distance / speed;
		if ( since > 0.f ) { shake = ( std::max )( shake, get_strength( bell, i, distance * 0.6f ) * std::exp( -since * 4.5f ) ); }
	}
	return shake < 0.01f ? 0.f : shake;
}

/// 鐘そのものの光 (0..1)。鳴るたびに光り、次に鳴るまでに薄れる
inline float get_glow( const BellComponent& bell )
{
	float glow = 0.f;
	for ( int i = 0; i < toll_count; ++i )
	{
		const float age = get_age( bell, i );
		if ( age >= 0.f ) { glow = ( std::max )( glow, toll_levels[ i ] * std::exp( -age * 2.4f ) ); }
	}
	return glow < 0.01f ? 0.f : glow;
}

} // namespace blue_sky::ecs::bell_wave
