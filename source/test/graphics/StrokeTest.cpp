#include "pch.h"

#include <blue_sky/graphics/stroke/BrushTile.h>
#include <blue_sky/graphics/stroke/HandCamera.h>
#include <blue_sky/graphics/stroke/StrokeBuilder.h>

#include <DirectXPackedVector.h>

#include <algorithm>
#include <cmath>
#include <cstring>

/**
 * 筆を 1 本ずつ描く表現のテスト : 面から筆のデータを作る（StrokeBuilder）・手の遅れ（HandCamera）
 */

using namespace blue_sky::graphics::stroke;
using blue_sky::Vector;

namespace
{

/// 4 隅（時計回り）から、三角形 2 つの面を足す
void add_quad( std::vector< SurfaceTriangle >& triangles, SurfaceTriangle::Float3 a, SurfaceTriangle::Float3 b, SurfaceTriangle::Float3 c, SurfaceTriangle::Float3 d, SurfaceTriangle::Float3 normal )
{
	triangles.push_back( { { a, b, c }, normal } );
	triangles.push_back( { { a, c, d }, normal } );
}

/// 1 辺 size の、上向きの床
std::vector< SurfaceTriangle > make_floor( float size )
{
	std::vector< SurfaceTriangle > triangles;
	add_quad( triangles, { 0.f, 0.f, 0.f }, { 0.f, 0.f, size }, { size, 0.f, size }, { size, 0.f, 0.f }, { 0.f, 1.f, 0.f } );
	return triangles;
}

float half( std::uint16_t v ) { return DirectX::PackedVector::XMConvertHalfToFloat( v ); }
bool is_run( const Stroke& s ) { return half( s.params[ 3 ] ) > 15.f; }
bool is_line( const Stroke& s ) { return half( s.params[ 3 ] ) > 5.f && ! is_run( s ); }

} // namespace

TEST( StrokeBuilderTest, 頂点の並びは入力レイアウトと同じ28バイト )
{
	EXPECT_EQ( sizeof( Stroke ), 28u );
}

TEST( StrokeBuilderTest, 面が無ければ筆も無い )
{
	EXPECT_TRUE( build_strokes( {} ).empty() );
	EXPECT_TRUE( build_strokes( { { { { 0.f, 0.f, 0.f }, { 0.f, 0.f, 0.f }, { 1.f, 0.f, 0.f } }, { 0.f, 1.f, 0.f } } } ).empty() );	// つぶれた三角形
}

TEST( StrokeBuilderTest, 筆は面の上にあり面の端から大きくはみ出さない )
{
	const auto strokes = build_strokes( make_floor( 4.f ) );
	ASSERT_GT( strokes.size(), 1000u );

	for ( const auto& s : strokes )
	{
		EXPECT_NEAR( s.position[ 1 ], 0.f, 1e-4f );
		EXPECT_GE( s.normal[ 1 ], 126 );
		EXPECT_LE( std::abs( s.direction[ 1 ] ), 1 );

		// 筆の先（中心 ± 向き × 長さの半分）が、面から 15 センチより外へ出ない
		for ( const float sign : { -1.f, 1.f } )
		{
			for ( const int axis : { 0, 2 } )
			{
				const float tip = s.position[ axis ] + s.direction[ axis ] / 127.f * half( s.params[ 0 ] ) * sign;
				EXPECT_GT( tip, -0.15f );
				EXPECT_LT( tip, 4.15f );
			}
		}
	}
}

TEST( StrokeBuilderTest, 輪郭の線は面の端に引き平らな継ぎ目には引かない )
{
	const auto strokes = build_strokes( make_floor( 4.f ) );
	int count = 0;

	for ( const auto& s : strokes )
	{
		if ( ! is_line( s ) ) { continue; }
		++count;

		const float x = s.position[ 0 ], z = s.position[ 2 ];
		EXPECT_TRUE( std::abs( x ) < 1e-3f || std::abs( x - 4.f ) < 1e-3f || std::abs( z ) < 1e-3f || std::abs( z - 4.f ) < 1e-3f );
	}

	EXPECT_GE( count, 12 );	// 4 辺 × 3 本（1.6 メートルまで）
}

TEST( StrokeBuilderTest, 折れ目には輪郭の線を引く )
{
	auto triangles = make_floor( 1.f );
	add_quad( triangles, { 0.f, 0.f, 1.f }, { 0.f, 1.f, 1.f }, { 1.f, 1.f, 1.f }, { 1.f, 0.f, 1.f }, { 0.f, 0.f, -1.f } );

	const auto strokes = build_strokes( triangles );

	EXPECT_TRUE( std::any_of( strokes.begin(), strokes.end(), [] ( const Stroke& s )
	{
		return is_line( s ) && std::abs( s.position[ 1 ] ) < 1e-3f && std::abs( s.position[ 2 ] - 1.f ) < 1e-3f;
	} ) );
}

namespace
{

/// 塗りの筆のうち、向きの axis の成分が大きい（45 度より沿っている）ものの割合
float get_ratio_along( const std::vector< Stroke >& strokes, int axis )
{
	int count = 0, total = 0;

	for ( const auto& s : strokes )
	{
		if ( is_line( s ) ) { continue; }
		++total;
		count += std::abs( s.direction[ axis ] ) > 90 ? 1 : 0;
	}

	return static_cast< float >( count ) / total;
}

/// 幅 width・高さ height の壁
std::vector< SurfaceTriangle > make_wall( float width, float height )
{
	std::vector< SurfaceTriangle > triangles;
	add_quad( triangles, { 0.f, 0.f, 0.f }, { 0.f, height, 0.f }, { width, height, 0.f }, { width, 0.f, 0.f }, { 0.f, 0.f, -1.f } );
	return triangles;
}

} // namespace

TEST( StrokeBuilderTest, 広い壁は高くても横に細い柱は縦に塗る )
{
	EXPECT_GT( get_ratio_along( build_strokes( make_wall( 8.f, 30.f ) ), 0 ), 0.75f );
	EXPECT_GT( get_ratio_along( build_strokes( make_wall( 0.4f, 4.f ) ), 1 ), 0.75f );
}

TEST( StrokeBuilderTest, 床は長い辺に沿って塗る )
{
	std::vector< SurfaceTriangle > triangles;
	add_quad( triangles, { 0.f, 0.f, 0.f }, { 0.f, 0.f, 20.f }, { 4.f, 0.f, 20.f }, { 4.f, 0.f, 0.f }, { 0.f, 1.f, 0.f } );

	EXPECT_GT( get_ratio_along( build_strokes( triangles ), 2 ), 0.75f );
}

TEST( StrokeBuilderTest, 数は上限を大きく越えない )
{
	StrokeOptions options;
	options.max_stroke_count = 20000;

	EXPECT_LT( build_strokes( make_floor( 200.f ), options ).size(), 24000u );
}

TEST( StrokeBuilderTest, 同じ面からは同じ筆ができる )
{
	const auto a = build_strokes( make_floor( 2.f ) );
	const auto b = build_strokes( make_floor( 2.f ) );

	ASSERT_EQ( a.size(), b.size() );
	EXPECT_EQ( std::memcmp( a.data(), b.data(), a.size() * sizeof( Stroke ) ), 0 );
}

TEST( StrokeCellTest, 全部の筆がどれか1つの区画に入り区画の球に収まる )
{
	auto strokes = build_strokes( make_floor( 20.f ) );
	const size_t count = strokes.size();
	const auto cells = sort_into_cells( strokes );

	ASSERT_EQ( strokes.size(), count );
	EXPECT_GT( cells.size(), 10u );

	size_t next = 0;

	for ( const auto& cell : cells )
	{
		EXPECT_EQ( cell.first, next );
		next += cell.count;

		for ( size_t n = cell.first; n < cell.first + cell.count; ++n )
		{
			const auto& p = strokes[ n ].position;
			const float dx = p[ 0 ] - cell.center[ 0 ], dy = p[ 1 ] - cell.center[ 1 ], dz = p[ 2 ] - cell.center[ 2 ];

			EXPECT_LE( std::sqrt( dx * dx + dy * dy + dz * dz ), cell.radius );
			EXPECT_EQ( is_line( strokes[ n ] ), cell.width == 0.f );
		}
	}

	EXPECT_EQ( next, count );
}

TEST( HandCameraTest, 最初は視点と同じ場所にいる )
{
	HandCamera hand;
	hand.update( Vector( 1.f, 2.f, 3.f, 1.f ), Vector( 0.f, 0.f, 1.f ), Vector( 0.f, 1.f, 0.f ), 1.f / 60.f );

	EXPECT_NEAR( Vector( hand.get_eye( 0 ) - Vector( 1.f, 2.f, 3.f, 1.f ) ).length(), 0.f, 1e-5f );
}

TEST( HandCameraTest, 動くと遅れて追いかけ行き過ぎてから止まる )
{
	HandCamera hand;
	const Vector front( 0.f, 0.f, 1.f ), up( 0.f, 1.f, 0.f );

	hand.update( Vector( 0.f, 0.f, 0.f, 1.f ), front, up, 1.f / 60.f );
	hand.update( Vector( 1.f, 0.f, 0.f, 1.f ), front, up, 1.f / 60.f );
	EXPECT_LT( hand.get_eye( 0 ).x(), 0.5f );	// まだ追いついていない

	float highest = 0.f;

	for ( int n = 0; n < 180; ++n )
	{
		hand.update( Vector( 1.f, 0.f, 0.f, 1.f ), front, up, 1.f / 60.f );
		highest = std::max( highest, hand.get_eye( 0 ).x() );
	}

	EXPECT_GT( highest, 1.05f );
	EXPECT_LT( highest, 1.6f );
	EXPECT_NEAR( hand.get_eye( 0 ).x(), 1.f, 0.01f );
}

TEST( HandCameraTest, 遠くへ飛んだら追いかけずに移る )
{
	HandCamera hand;
	const Vector front( 0.f, 0.f, 1.f ), up( 0.f, 1.f, 0.f );

	hand.update( Vector( 0.f, 0.f, 0.f, 1.f ), front, up, 1.f / 60.f );
	hand.update( Vector( 50.f, 0.f, 0.f, 1.f ), front, up, 1.f / 60.f );

	EXPECT_NEAR( hand.get_eye( 0 ).x(), 50.f, 1e-4f );
}

/// 走りすぎる筆は、塗りの筆より少なく、面の中から始まって面の端を越えない所を終点にする（越えるのは描くとき）。自分の区画に分かれる
TEST( StrokeBuilderTest, RunStrokesStayOnFaceAndHaveOwnCells )
{
	auto strokes = build_strokes( make_floor( 4.f ) );
	std::size_t run_count = 0, end_at_edge = 0;

	for ( const auto& s : strokes )
	{
		if ( ! is_run( s ) )
		{
			continue;
		}

		++run_count;
		const float length = half( s.params[ 0 ] );

		for ( const float sign : { -1.f, 1.f } )
		{
			const float x = s.position[ 0 ] + s.direction[ 0 ] / 127.f * length * sign;
			const float z = s.position[ 2 ] + s.direction[ 2 ] / 127.f * length * sign;

			EXPECT_GT( std::min( x, z ), -0.05f );
			EXPECT_LT( std::max( x, z ), 4.05f );
			end_at_edge += sign > 0.f && ( std::min( x, z ) < 0.05f || std::max( x, z ) > 3.95f );
		}
	}

	EXPECT_GT( run_count, 20u );
	EXPECT_LT( run_count, strokes.size() / 10 );
	EXPECT_GT( end_at_edge, run_count / 5 );

	const auto cells = sort_into_cells( strokes );

	for ( const auto& cell : cells )
	{
		for ( std::size_t n = cell.first; n < cell.first + cell.count; ++n )
		{
			ASSERT_EQ( is_run( strokes[ n ] ), cell.is_run );
		}
	}
}

/// 下塗りの筆の跡 : ほとんどの所が筆で覆われ、指しているます目が正しく、継ぎ目をまたいでもつながる
TEST( BrushTileTest, CoversAndWraps )
{
	using blue_sky::graphics::stroke::BrushTile;

	const BrushTile tile = BrushTile::build();
	ASSERT_EQ( tile.pixels.size(), static_cast< std::size_t >( BrushTile::WIDTH ) * BrushTile::HEIGHT * 4 );

	for ( int variant = 0; variant < BrushTile::VARIANT_COUNT; ++variant )
	{
		const int top = variant * BrushTile::VARIANT_HEIGHT;
		int covered = 0, is_same_across_seam = 0;

		for ( int y = 0; y < BrushTile::VARIANT_HEIGHT; ++y )
		{
			for ( int x = 0; x < BrushTile::WIDTH; ++x )
			{
				const int code = tile.at( x, top + y )[ 0 ];
				ASSERT_LE( code, 15 );
				covered += code != 0;
			}

			// 左右の継ぎ目 : 右端と左端が同じ筆なら、横のずれがちょうど 1 違う
			const int right = tile.at( BrushTile::WIDTH - 1, top + y )[ 0 ], left = tile.at( 0, top + y )[ 0 ];
			is_same_across_seam += right != 0 && left != 0 && right - left == 1;
		}

		EXPECT_GT( covered, BrushTile::WIDTH * BrushTile::VARIANT_HEIGHT * 7 / 10 );
		EXPECT_GT( is_same_across_seam, BrushTile::VARIANT_HEIGHT / 3 );
	}
}

TEST( StrokeBuilderTest, 引き伸ばした面では筆を伸ばさずに数を増やす )
{
	const auto small = build_strokes( make_floor( 1.f ) );
	const auto scaled = build_strokes( scale_surface( make_floor( 1.f ), { 8.f, 1.f, 8.f } ) );
	const auto real = build_strokes( make_floor( 8.f ) );

	EXPECT_EQ( scaled.size(), real.size() );		// 初めからその大きさだった床と同じ筆になる
	EXPECT_GT( scaled.size(), small.size() * 8 );
}

TEST( StrokeBuilderTest, 大きさは近い段に丸めずれは1割まで )
{
	EXPECT_FLOAT_EQ( round_size( 1.f ), 1.f );
	EXPECT_FLOAT_EQ( round_size( 8.f ), 8.f );
	EXPECT_FLOAT_EQ( round_size( 0.51f ), 0.5f );

	for ( float size = 0.05f; size < 100.f; size *= 1.07f )
	{
		EXPECT_NEAR( size / round_size( size ), 1.f, 0.1f );
	}
}
