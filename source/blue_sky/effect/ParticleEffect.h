#pragma once

#include <core/math/Vector.h>
#include <core/type.h>

#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <vector>

/**
 * 粒子の効果（煙・土ぼこりなど、絵を貼った板を重ねて見せるもの）の設定と動き
 *
 * 新しい効果は、ParticleEffectSetting を 1 つ書いて ParticleEffectSystem::emit に渡せば出る（例 : Scene/ChaseSmoke.h）。
 * 粒 1 つの場所・大きさ・濃さは、出たときに決めた値と、出てからの時間だけで決まる（1 コマごとに積み上げない）ので、描かずにテストできる。
 */
namespace blue_sky::effect
{

using core::math::Vector;

struct Range
{
	float low  = 0.f;
	float high = 0.f;
};

/// 粒の広がる形
enum class ParticleShape
{
	Ball,    ///< 球。radius は中心からの距離、height は向きの上下（-1 : 真下　0 : 水平　1 : 真上）
	Ring,    ///< 輪。radius は水平の距離、height は中心からの高さ (m)
};

/// 粒の出し方 1 種類。長さは m、時間は s
struct ParticleLayer
{
	int   count = 16;

	// 広がりきったときの場所（効果の中心から）
	ParticleShape shape = ParticleShape::Ball;
	Range radius = { 0.f, 1.f };
	Range height = { -1.f, 1.f };

	// 時間
	Range birth = { 0.f, 0.f };       ///< 出る時刻。この間に、順に出す
	Range life  = { 1.f, 1.f };       ///< 出てから薄れはじめるまで
	float fade_in  = 0.06f;
	float fade_out = 1.f;

	// 広がり方
	float burst_speed = 6.f;          ///< 一気に広がってだんだん止まる。大きいほど速い。0 なら open_time を使う
	float open_time   = 1.f;          ///< burst_speed が 0 のとき、ゆっくり広がりきるまでの時間
	float rise        = 0.f;          ///< 昇る速さ (m/s)
	float fade_rise   = 0.f;          ///< 薄れながら昇る高さ (m)
	float gravity     = 0.f;          ///< 落ちる加速度 (m/s^2)

	// 見た目
	Range size  = { 0.5f, 1.f };      ///< 広がりきったときの、板の半分の大きさ
	float start_scale = 0.25f;        ///< 出た瞬間の大きさの割合
	float grow        = 0.03f;        ///< 1 秒に膨らむ割合
	float fade_grow   = 0.30f;        ///< 薄れながら膨らむ割合
	float alpha       = 0.92f;
	float angle       = 0.6f;         ///< はじめの傾きの幅 (rad)。光の向きつきの絵は、大きくしすぎると陰が逆さになる
	float spin        = 0.10f;        ///< 回る速さの幅 (rad/s)
};

/// 効果 1 種類の設定。効果が消えるまで残る所（static な定数など）に置く
struct ParticleEffectSetting
{
	std::vector< ParticleLayer > layers;

	/**
	 * 粒の絵。columns x rows に並べた絵から、粒ごとに 1 つ選ぶ
	 *
	 * 赤・緑・青は、右・上・左から光を当てたときの明るさ。不透明度は濃さ（tools/chase_assets の make_smoke が作る smoke.png の形式）。
	 * 陰の要らない効果は、赤・緑・青を同じにした絵でよい
	 */
	std::string texture;
	int columns = 1;
	int rows    = 1;

	core::Color sun_color   = core::Color( 1.03f, 0.95f, 0.80f, 1.f );    ///< 日の当たる所に足す色
	core::Color shade_color = core::Color( 0.40f, 0.45f, 0.56f, 1.f );    ///< 陰の色（空の光）

	Vector origin;                    ///< 粒が出る所（効果の中心から）
	Vector wind;                      ///< 流れる速さ (m/s)
	float  sway = 0.f;                ///< ゆらぎの幅 (m)

	float softness  = 0.7f;           ///< 物との境目をぼかす厚み (m)
	float near_fade = 1.1f;           ///< 目の前で薄くする距離 (m)

	bool is_blocked = true;           ///< 壁の向こうへ広げない
	bool is_shaded  = true;           ///< 日の向きと、建物の陰に合わせる。false なら、どこでも同じ明るさ
};

/// 粒 1 つ。出たときに決まり、その後は変わらない
struct Particle
{
	const ParticleLayer* layer = nullptr;
	Vector offset;                    ///< 広がりきったときの場所（効果の中心から）
	float  size  = 1.f;
	float  birth = 0.f;
	float  life  = 0.f;
	float  angle = 0.f;
	float  spin  = 0.f;
	float  phase = 0.f;
	float  sun   = 1.f;               ///< 日の当たり具合（0 : 建物の陰　1 : 日なた）
	int    tile  = 0;
	bool   is_flipped = false;
};

/// ある時刻の粒
struct ParticleState
{
	Vector offset;
	float  size  = 0.f;
	float  angle = 0.f;
	float  alpha = 0.f;
};

inline float smooth( float x )
{
	x = std::clamp( x, 0.f, 1.f );
	return x * x * ( 3.f - 2.f * x );
}

/// 最後の粒が消える時刻 (s)
inline float get_duration( const ParticleEffectSetting& setting )
{
	float duration = 0.f;
	for ( const auto& l : setting.layers ) { duration = ( std::max )( duration, l.birth.high + l.life.high + l.fade_out ); }
	return duration;
}

/// 粒を決める。seed が同じなら同じ形になる
inline std::vector< Particle > make_particles( const ParticleEffectSetting& setting, unsigned int seed )
{
	std::mt19937 engine( seed );
	auto random = [&] ( const Range& r ) { return r.low + ( r.high - r.low ) * std::uniform_real_distribution< float >( 0.f, 1.f )( engine ); };
	std::vector< Particle > particles;

	for ( const auto& layer : setting.layers )
	{
		const float turn = random( { 0.f, 6.2831853f } );
		for ( int i = 0; i < layer.count; ++i )
		{
			Particle p;
			p.layer = & layer;

			// 黄金角ずつ回し、どの向きにも偏りなく置く。距離は、外側ほど広いぶん多くする
			const float yaw  = turn + i * 2.3999632f + random( { -0.3f, 0.3f } );
			const float r    = std::sqrt( random( { layer.radius.low * layer.radius.low, layer.radius.high * layer.radius.high } ) );
			const float h    = random( layer.height );
			const float flat = layer.shape == ParticleShape::Ball ? r * std::sqrt( ( std::max )( 0.f, 1.f - h * h ) ) : r;
			p.offset = Vector( std::sin( yaw ) * flat, layer.shape == ParticleShape::Ball ? h * r : h, std::cos( yaw ) * flat );

			p.birth = layer.birth.low + ( layer.birth.high - layer.birth.low ) * ( i + random( { 0.f, 1.f } ) ) / layer.count;
			p.life  = random( layer.life );
			p.size  = random( layer.size );
			p.angle = random( { -layer.angle, layer.angle } );
			p.spin  = random( { -layer.spin, layer.spin } );
			p.phase = random( { 0.f, 6.2831853f } );
			p.tile  = i % ( setting.columns * setting.rows );
			p.is_flipped = random( { 0.f, 1.f } ) < 0.5f;
			particles.push_back( p );
		}
	}
	return particles;
}

/// 効果が出てから age 秒後の粒
inline ParticleState get_state( const ParticleEffectSetting& setting, const Particle& p, float age )
{
	ParticleState s;
	const float t = age - p.birth;
	if ( t <= 0.f ) { return s; }

	const auto& l = *p.layer;
	const float fade = l.fade_out > 0.f ? smooth( ( t - p.life ) / l.fade_out ) : ( t < p.life ? 0.f : 1.f );
	const float open = l.burst_speed > 0.f ? 1.f - std::exp( -l.burst_speed * t ) : smooth( t / l.open_time );

	s.offset = setting.origin + ( p.offset - setting.origin ) * open + setting.wind * t;
	s.offset += Vector( std::sin( age * 0.9f + p.phase ), std::sin( age * 0.7f + p.phase * 1.7f ) * 0.6f, std::cos( age * 0.8f + p.phase ) ) * ( setting.sway * open );
	s.offset += Vector( 0.f, l.rise * t + l.fade_rise * fade - 0.5f * l.gravity * t * t, 0.f );

	s.size  = p.size * ( l.start_scale + ( 1.f - l.start_scale ) * open ) * ( 1.f + l.grow * t + l.fade_grow * fade );
	s.angle = p.angle + p.spin * ( t + 6.f * open );
	s.alpha = l.alpha * ( l.fade_in > 0.f ? smooth( t / l.fade_in ) : 1.f ) * ( 1.f - fade );
	return s;
}

} // namespace blue_sky::effect
