#pragma once

#include <core/type.h>

#include <algorithm>
#include <cmath>

namespace core::graphics
{

/**
 * 太陽から見た絵（影の奥行きの絵）に写す範囲
 *
 * 太陽は平行な光なので、遠近はつかない。写す範囲は、太陽から見た縦・横・奥行きの箱になる
 */
class SunView
{
private:
	Matrix rotation_;							///< 世界 → 太陽から見た向き
	float_t left_ = 0.f, bottom_ = 0.f;			///< 絵の左下（太陽から見た座標）
	float_t width_ = 1.f, height_ = 1.f;		///< 絵に写る大きさ (m)
	float_t near_ = 0.f, far_ = 1.f;

	/// 太陽から見た座標（x : 右　y : 上　z : 奥）
	Vector to_sun( const Vector& p ) const { return Vector( p.x(), p.y(), p.z(), 1.f ) * rotation_; }

public:
	/**
	 * 世界の箱が、ちょうど収まる範囲
	 *
	 * @param light 光の進む向き（長さは問わない）
	 */
	static SunView make_to_cover( const Vector& light, const Vector& lower, const Vector& upper )
	{
		SunView v;
		const Vector up = std::abs( light.x() ) + std::abs( light.y() ) > 0.01f * std::abs( light.z() ) ? Vector( 0.f, 0.f, 1.f ) : Vector( 0.f, 1.f, 0.f );
		v.rotation_.set_look_at( Vector( 0.f, 0.f, 0.f, 1.f ), Vector( light.x(), light.y(), light.z(), 1.f ), up );

		Vector low( 1e30f, 1e30f, 1e30f ), high( -1e30f, -1e30f, -1e30f );
		for ( int i = 0; i < 8; ++i )
		{
			const Vector p = v.to_sun( Vector( i & 1 ? upper.x() : lower.x(), i & 2 ? upper.y() : lower.y(), i & 4 ? upper.z() : lower.z() ) );
			low  = Vector( std::min( low.x(), p.x() ),  std::min( low.y(), p.y() ),  std::min( low.z(), p.z() ) );
			high = Vector( std::max( high.x(), p.x() ), std::max( high.y(), p.y() ), std::max( high.z(), p.z() ) );
		}

		constexpr float_t margin = 1.f;    // 端の物が、絵の縁にかからないように
		v.left_ = low.x() - margin;
		v.bottom_ = low.y() - margin;
		v.width_ = high.x() - low.x() + margin * 2.f;
		v.height_ = high.y() - low.y() + margin * 2.f;
		v.near_ = low.z() - margin;
		v.far_ = high.z() + margin;
		return v;
	}

	/**
	 * 同じ向き・同じ奥行きのまま、中心のまわりだけを写す範囲
	 *
	 * 絵の画素の幅ずつしか動かさない（中心と一緒に少しずつ動かすと、影の縁がちらつく）
	 *
	 * @param size 写す幅 (m)
	 * @param resolution 絵の 1 辺の画素の数
	 */
	SunView make_around( const Vector& center, float_t size, uint_t resolution ) const
	{
		const float_t texel = size / static_cast< float_t >( resolution );
		const Vector p = to_sun( center );

		SunView v = * this;
		v.width_ = v.height_ = size;
		v.left_   = std::floor( ( p.x() - size * 0.5f ) / texel ) * texel;
		v.bottom_ = std::floor( ( p.y() - size * 0.5f ) / texel ) * texel;
		return v;
	}

	/// 世界の座標 → 絵の上の場所（x・y は -1..1、z は奥行き 0..1）
	Matrix get_matrix() const
	{
		Matrix m = rotation_;
		m *= Matrix().set_translation( -( left_ + width_ * 0.5f ), -( bottom_ + height_ * 0.5f ), -near_ );
		m *= Matrix().set_orthographic( width_, height_, 0.f, far_ - near_ );
		return m;
	}

	/// 絵の 1 画素の幅 (m)
	float_t get_texel_size( uint_t resolution ) const { return std::max( width_, height_ ) / static_cast< float_t >( resolution ); }

}; // class SunView

} // namespace core::graphics
