#pragma once

#include <algorithm>

/**
 * 敵が近づく音の大きさ（追いかけっこ）
 *
 * 音の位置による弱まり方はゆるやかで、それだけでは「近づいてきた」が分からない。距離に応じて、さらに差を付ける。
 * 後ろから来る敵にも、耳を澄ませていれば、逃げられるうちに気づけるようにする。
 */
namespace blue_sky::chase_presence
{

constexpr float hum_radius = 13.f;    ///< 体の動力のうなりが聞こえはじめる距離 (m)。立ち止まっている敵の気配も分かる
constexpr float reach_time = 0.55f;   ///< 手が届いてから、つかむまでの時間 (s)。腕を伸ばす音が鳴る。その間に離れれば、捕まらない

/// 足音の大きさ : 3m までは最大で、遠いほど小さい（24m から先は、かすかに聞こえるだけ）
inline float get_step_volume( float distance ) { const float t = std::clamp( 1.f - ( distance - 3.f ) / 21.f, 0.f, 1.f ); return 0.12f + 0.88f * t * t; }

/// 体の動力のうなりの大きさ : 近いほど大きい。0 なら聞こえない
inline float get_hum_volume( float distance ) { const float t = std::clamp( 1.f - ( distance - 1.5f ) / ( hum_radius - 1.5f ), 0.f, 1.f ); return 0.85f * t * t; }

/// 追ってくる敵の音の大きさ。遠くでも聞こえ、すぐ後ろでは、はっきり大きい
inline float get_chase_volume( float distance ) { return 0.3f + 0.7f * std::clamp( 1.f - ( distance - 3.f ) / 20.f, 0.f, 1.f ); }

} // namespace blue_sky::chase_presence
