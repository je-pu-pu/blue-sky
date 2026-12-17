#include "pch.h"

#include <blue_sky/graphics/stroke/HumanTouch.h>

#include <algorithm>
#include <cmath>
#include <sstream>

/**
 * 2012 年の blue-sky-canvas-3d の筆（HumanTouchCanvas）のテスト
 */

using namespace blue_sky::graphics::stroke;

namespace
{

HumanTouchModel load( const char* text )
{
	std::istringstream in( text );
	return HumanTouchModel::load( in );
}

/// 揺れを止め、頂点がすぐ目標に着く設定
HumanTouchOptions make_still_options()
{
	HumanTouchOptions options;
	options.vertex_shake = 0.f;
	options.vertex_follow = 1.f;
	return options;
}

/// 画面の真ん中を通る横線（真ん中から左右へ 192 画素ずつ）
const char* const LINE = "v -3.2 0 0\nv 3.2 0 0\nf 1 2\n";

float get_right_end( const HumanTouchCanvas& canvas )
{
	float x = 0.f;
	for ( const auto& s : canvas.get_segments() ) { x = std::max( { x, s.from[ 0 ], s.to[ 0 ] } ); }
	return x;
}

} // namespace

TEST( HumanTouchTest, 区間の並びは入力レイアウトと同じ28バイト )
{
	EXPECT_EQ( sizeof( HumanTouchSegment ), 28u );
}

TEST( HumanTouchTest, OBJの線と面と独自の色を読む )
{
	const auto model = load( "v 1 2 3\nv 0 0 0\nv 0 0 0\nv 0 0 0\nf 1 2\nf 1 2 3 4\r\nc 10 20 30\nf 4 3 2 1\nf 1 2 3\nf 1 9\n" );

	ASSERT_EQ( model.vertices.size(), 4u );
	EXPECT_EQ( model.vertices[ 0 ], ( HumanTouchModel::Float3 { 1.f, -3.f, 2.f } ) );
	EXPECT_EQ( model.lines.size(), 1u );			// 無い頂点を指す線は捨てる
	ASSERT_EQ( model.faces.size(), 2u );			// 3 角形は描かない
	EXPECT_EQ( model.faces[ 0 ].color, ( HumanTouchModel::Color { 164, 188, 151 } ) );
	EXPECT_EQ( model.faces[ 1 ].color, ( HumanTouchModel::Color { 10, 20, 30 } ) );
}

TEST( HumanTouchTest, 当時の値なら線は終点で止まりだんだん太くなる )
{
	HumanTouchCanvas canvas;
	canvas.draw( load( LINE ), make_still_options() );

	const auto& segments = canvas.get_segments();
	ASSERT_FALSE( segments.empty() );
	EXPECT_NEAR( segments.front().from[ 0 ], 360.f - 192.f, 1.f );
	EXPECT_NEAR( get_right_end( canvas ), 360.f + 192.f, 1.5f );
	EXPECT_NEAR( segments.front().width[ 0 ], 1.f, 1e-4f );
	EXPECT_NEAR( segments.back().width[ 1 ], 32.f, 1e-4f );
	EXPECT_NEAR( static_cast< float >( canvas.get_statistics().circles ), 385.f, 5.f );
	EXPECT_LT( segments.size(), 20u );		// 円 385 個分が、少しの帯になる
}

TEST( HumanTouchTest, 向きを直すのが遅いと終点を通り過ぎて走りすぎる )
{
	auto options = make_still_options();
	options.direction_offset = 0.25f;
	options.direction_fix = 0.002f;
	options.direction_fix_plus = 0.00005f;

	HumanTouchCanvas canvas;
	canvas.draw( load( LINE ), options );

	// 長さ 384 の線なのに、止まらずに長く歩く。上限の歩数では必ず止まる
	EXPECT_GT( canvas.get_statistics().steps, 450u );
	EXPECT_LE( canvas.get_statistics().steps, 1000u );
}

TEST( HumanTouchTest, 円で描くと歩の数だけ円になる )
{
	auto options = make_still_options();
	options.is_circle = true;

	HumanTouchCanvas canvas;
	canvas.draw( load( LINE ), options );

	EXPECT_NEAR( static_cast< float >( canvas.get_segments().size() ), static_cast< float >( canvas.get_statistics().circles ), 2.f );
	EXPECT_EQ( canvas.get_segments().front().from[ 0 ], canvas.get_segments().front().to[ 0 ] );
}

TEST( HumanTouchTest, 手前の線に隠れた線は途切れる )
{
	// 手前の縦線と、奥の横線
	const auto model = load( "v 0 -2 -3.2\nv 0 -2 3.2\nv -3.2 2 0\nv 3.2 2 0\nf 1 2\nf 3 4\n" );

	HumanTouchCanvas canvas;
	canvas.draw( model, make_still_options() );

	EXPECT_LT( canvas.get_statistics().circles + 8, canvas.get_statistics().steps );	// ます目 1 つ分ほど、描かなかった歩がある

	// 横線の帯は、縦線のある X = 360 をまたがない
	for ( const auto& s : canvas.get_segments() )
	{
		if ( std::abs( s.from[ 1 ] - s.to[ 1 ] ) < 2.f )
		{
			EXPECT_FALSE( s.from[ 0 ] < 355.f && s.to[ 0 ] > 365.f );
		}
	}
}

TEST( HumanTouchTest, 面は向かい合う辺の間を渡る筆で塗る )
{
	const auto model = load( "v -1 0 1\nv 1 0 1\nv 1 0 -1\nv -1 0 -1\nf 1 2 3 4\n" );

	HumanTouchCanvas canvas;
	canvas.draw( model, make_still_options() );

	EXPECT_NEAR( static_cast< float >( canvas.get_statistics().strokes ), 9.f, 1.f );	// 高さ 120 画素を 12 画素おき（最後の 1 本は当時も引かない）
}
