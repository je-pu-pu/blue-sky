#include "pch.h"

#include <Scene/ChaseBurst.h>
#include <Scene/ChaseRun.h>

// 敵の連射（追いかけっこ）

namespace burst = blue_sky::chase_burst;
using core::math::Vector;

namespace
{

/// 10m 先を横へ speed で動く相手へ 1 回連射したとき、狙いが体に合っている弾の数
int count_on_target( float speed )
{
	const Vector gun( 0.f, 1.f, 0.f );
	Vector target( 0.f, 1.f, 10.f );
	Vector aim = burst::get_first_aim( gun, target );
	int count = 0;
	for ( int i = 0; i < burst::rounds; ++i )
	{
		if ( ( aim - target ).length() < burst::hit_radius ) { ++count; }
		target = target + Vector( speed * burst::interval, 0.f, 0.f );
		aim = burst::track( aim, target, burst::interval );
	}
	return count;
}

} // namespace

TEST( ChaseBurstTest, はじめの数発は手前の地面に外れ_立っていると当たりはじめる )
{
	const Vector gun( 0.f, 1.f, 0.f ), target( 0.f, 1.f, 10.f );
	EXPECT_GT( ( burst::get_first_aim( gun, target ) - target ).length(), burst::hit_radius * 2.f );
	EXPECT_LT( burst::get_first_aim( gun, target ).y(), 0.3f );

	const int hits = count_on_target( 0.f );
	EXPECT_LE( hits, burst::rounds - 3 );
	EXPECT_GE( hits, burst::rounds / 2 );
}

TEST( ChaseBurstTest, 横へ走り抜けると当たらず_歩くと当たることがある )
{
	EXPECT_EQ( 0, count_on_target( blue_sky::chase_run::run_speed ) );
	EXPECT_LT( count_on_target( blue_sky::chase_run::walk_speed ), count_on_target( 0.f ) );
}

TEST( ChaseBurstTest, 無傷なら_1_回の連射では倒れない )
{
	EXPECT_LT( count_on_target( 0.f ) * burst::damage, 100.f );
}

TEST( ChaseBurstTest, 遠いほど当たりにくい )
{
	EXPECT_GT( burst::get_hit_rate( 4.f ), burst::get_hit_rate( 10.f ) );
	EXPECT_GT( burst::get_hit_rate( 10.f ), burst::get_hit_rate( 18.f ) );
}
