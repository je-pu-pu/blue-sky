#include "pch.h"

#include <core/graphics/SunView.h>

#include <gtest/gtest.h>

using core::Vector;
using core::graphics::SunView;

namespace
{

const Vector light( -1.f, -2.f, 0.5f ), lower( -80.f, 0.f, -70.f ), upper( 90.f, 40.f, 85.f );

Vector project( const SunView& v, const Vector& p ) { return Vector( p.x(), p.y(), p.z(), 1.f ) * v.get_matrix(); }

} // namespace

TEST( SunViewTest, 箱の角がすべて絵に入る )
{
	const auto v = SunView::make_to_cover( light, lower, upper );

	for ( int i = 0; i < 8; ++i )
	{
		const Vector p = project( v, Vector( i & 1 ? upper.x() : lower.x(), i & 2 ? upper.y() : lower.y(), i & 4 ? upper.z() : lower.z() ) );
		EXPECT_LT( std::abs( p.x() ), 1.f );
		EXPECT_LT( std::abs( p.y() ), 1.f );
		EXPECT_GT( p.z(), 0.f );
		EXPECT_LT( p.z(), 1.f );
	}
}

TEST( SunViewTest, 光の向きに並ぶ点は絵の同じ所に写り_光の先ほど奥になる )
{
	const auto v = SunView::make_to_cover( light, lower, upper );
	const Vector from( 10.f, 30.f, 5.f );
	const Vector a = project( v, from ), b = project( v, from + light * 5.f );

	EXPECT_NEAR( a.x(), b.x(), 0.0001f );
	EXPECT_NEAR( a.y(), b.y(), 0.0001f );
	EXPECT_LT( a.z(), b.z() );
}

TEST( SunViewTest, まわりの絵は画素の幅ずつ動く )
{
	const auto all = SunView::make_to_cover( light, lower, upper );
	constexpr float size = 40.f;
	constexpr unsigned int resolution = 2048;
	const Vector point( 3.f, 0.f, 7.f );

	for ( int i = 0; i < 20; ++i )
	{
		// 中心を少しずつ動かしても、同じ点の、画素の中での位置は変わらない
		const auto position = [&] ( const Vector& center )
		{
			const float x = ( project( all.make_around( center, size, resolution ), point ).x() * 0.5f + 0.5f ) * resolution;
			return x - std::floor( x );
		};
		const float difference = std::abs( position( Vector( 0.f, 2.f, 0.f ) ) - position( Vector( i * 0.0137f, 2.f, i * 0.0071f ) ) );
		EXPECT_LT( std::min( difference, 1.f - difference ), 0.02f );
	}
}

TEST( SunViewTest, 真横や真下からの光でも行列が壊れない )
{
	for ( const Vector& l : { Vector( 0.f, -1.f, 0.f ), Vector( 0.f, 0.f, 1.f ), Vector( 1.f, 0.f, 0.f ) } )
	{
		const Vector p = project( SunView::make_to_cover( l, lower, upper ), Vector( 0.f, 10.f, 0.f ) );
		EXPECT_LT( std::abs( p.x() ), 1.f );
		EXPECT_LT( std::abs( p.y() ), 1.f );
	}
}
