#include "pch.h"

#include <blue_sky/chase/ChaseLean.h>

// 壁の陰から顔だけを出して覗く動き（追いかけっこ）

namespace lean = blue_sky::chase_lean;

TEST( ChaseLeanTest, 押している間だけ傾き_離すとまっすぐに戻る )
{
	float x = 0.f;
	for ( int i = 0; i < 30; ++i ) { x = lean::step( x, 1.f, 1.f, 1.f / 60.f ); }
	EXPECT_FLOAT_EQ( 1.f, x );

	for ( int i = 0; i < 30; ++i ) { x = lean::step( x, 0.f, 1.f, 1.f / 60.f ); }
	EXPECT_FLOAT_EQ( 0.f, x );
}

TEST( ChaseLeanTest, 顔は体の向きに対して左右へ出て_少し下がる )
{
	// yaw 0 は +z 向き。右は +x
	EXPECT_NEAR( lean::side, lean::offset( 1.f, 0.f ).x(), 1e-4f );
	EXPECT_NEAR( - lean::side, lean::offset( -1.f, 0.f ).x(), 1e-4f );
	EXPECT_NEAR( - lean::drop, lean::offset( 1.f, 0.f ).y(), 1e-4f );

	// 東（+x）を向くと、右は -z
	EXPECT_NEAR( - lean::side, lean::offset( 1.f, 1.5707963f ).z(), 1e-4f );
	EXPECT_NEAR( 0.f, lean::offset( 0.f, 1.f ).length(), 1e-6f );
}

TEST( ChaseLeanTest, 壁があると_すき間を残して手前で止まる )
{
	constexpr float length = lean::side + lean::wall_margin;
	EXPECT_FLOAT_EQ( 1.f, lean::limit_from_hit( 1.f, length ) );

	for ( const float wall : { 0.3f, 0.45f, 0.6f } )
	{
		const float limit = lean::limit_from_hit( wall / length, length );
		const float x = lean::step( 1.f, 1.f, limit, 1.f / 60.f );
		EXPECT_LE( lean::offset( x, 0.f ).x(), wall - lean::wall_margin + 1e-3f );
		EXPECT_GT( lean::offset( x, 0.f ).x(), wall - lean::wall_margin - 0.01f );
	}
	EXPECT_NEAR( 0.f, lean::limit_from_hit( 0.1f / length, length ), 1e-3f );
}
