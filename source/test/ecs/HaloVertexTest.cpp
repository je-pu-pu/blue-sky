#include "pch.h"

#include <blue_sky/ecs/system/HaloRenderSystem.h>

#include <algorithm>
#include <cmath>

// ---- 光っている物のにじみ : 光る線を、目の方を向く板にする ----

using core::math::Vector;
using blue_sky::ecs::HaloVertex;

namespace
{

std::vector< HaloVertex > make( const Vector& from, const Vector& to )
{
	std::vector< HaloVertex > vertices;
	blue_sky::ecs::add_halo_vertices( vertices, from, to, 0.5f, Vector( 0.f, 0.f, -10.f ), Vector( 1.f, 0.f, 0.f ), core::Color( 1.f, 0.f, 0.f, 1.f ) );
	return vertices;
}

} // namespace

TEST( HaloVertexTest, 棒の光は_長さと幅のぶんだけ外へ広がり_目に正対する )
{
	const auto v = make( Vector( -2.f, 1.f, 0.f ), Vector( 2.f, 1.f, 0.f ) );
	ASSERT_EQ( v.size(), 6u );
	const auto x = std::minmax_element( v.begin(), v.end(), [] ( const auto& a, const auto& b ) { return a.x < b.x; } );
	const auto y = std::minmax_element( v.begin(), v.end(), [] ( const auto& a, const auto& b ) { return a.y < b.y; } );
	EXPECT_NEAR( x.first->x, -2.5f, 0.01f );
	EXPECT_NEAR( x.second->x, 2.5f, 0.01f );
	EXPECT_NEAR( y.second->y - y.first->y, 1.f, 0.02f );
	EXPECT_NEAR( v[ 0 ].a, 8.f, 0.01f ) << "長さは、にじむ幅の 8 倍";
}

TEST( HaloVertexTest, 点の光と_まっすぐ向かってくる棒は_丸になる )
{
	for ( const Vector& to : { Vector( 0.f, 0.f, 0.f ), Vector( 0.f, 0.f, 3.f ) } )
	{
		const auto v = make( Vector( 0.f, 0.f, 0.f ), to );
		ASSERT_EQ( v.size(), 6u );
		EXPECT_NEAR( v[ 0 ].a, 0.f, 0.01f );
		for ( const auto& p : v ) { EXPECT_TRUE( std::isfinite( p.x ) && std::isfinite( p.y ) && std::isfinite( p.z ) ); }
		EXPECT_NEAR( std::abs( v[ 1 ].x - v[ 0 ].x ), 1.f, 0.01f );
	}
}

TEST( HaloVertexTest, 面の光は_面の縁からにじむ幅だけ外へ広がり_上を向いて寝ている )
{
	std::vector< HaloVertex > v;
	blue_sky::ecs::add_halo_face_vertices( v, Vector( -1.f, 0.05f, 0.f ), Vector( 1.f, 0.05f, 0.f ), Vector( 0.f, 1.f, 0.f ), 0.6f, 0.4f, core::Color( 1.f, 0.f, 0.f, 1.f ) );
	ASSERT_EQ( v.size(), 6u );
	for ( const auto& p : v )
	{
		EXPECT_NEAR( std::abs( p.x ), 1.4f, 0.001f );
		EXPECT_NEAR( p.y, 0.05f, 0.001f );
		EXPECT_NEAR( std::abs( p.z ), 1.f, 0.001f );
		EXPECT_NEAR( std::abs( p.v ), 1.5f + 1.f, 0.001f ) << "面の半分は、にじむ幅の 1.5 倍";
		EXPECT_NEAR( p.a, 5.f, 0.001f );
	}
}
