#include "pch.h"

#include <blue_sky/chase/ChaseBurst.h>
#include <blue_sky/chase/ChaseRun.h>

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

TEST( ChaseBurstTest, はじめの1発は手前の地面をかすめ_すぐに体を捉える )
{
	const Vector gun( 0.f, 1.f, 0.f ), target( 0.f, 1.f, 10.f );
	EXPECT_GT( ( burst::get_first_aim( gun, target ) - target ).length(), burst::hit_radius );
	EXPECT_LT( burst::get_first_aim( gun, target ).y(), 0.7f );
	EXPECT_GE( count_on_target( 0.f ), burst::rounds - 2 );
}

TEST( ChaseBurstTest, 開けた所を横へ走っても_ほとんどの弾が体を捉える )
{
	EXPECT_GE( count_on_target( blue_sky::chase_run::run_speed ), burst::rounds - 4 );
}

TEST( ChaseBurstTest, 無傷から1回の連射を浴びると深手を負うが_倒れはしない )
{
	const float expected = count_on_target( 0.f ) * burst::damage * burst::get_hit_rate( 10.f );
	EXPECT_GE( expected, 50.f );
	EXPECT_LT( count_on_target( 0.f ) * burst::damage, 100.f );
}

TEST( ChaseBurstTest, 遠いほど当たりにくい )
{
	EXPECT_GE( burst::get_hit_rate( 4.f ), burst::get_hit_rate( 10.f ) );
	EXPECT_GE( burst::get_hit_rate( 18.f ), 0.7f );
	EXPECT_GT( burst::get_hit_rate( 10.f ), burst::get_hit_rate( 18.f ) );
}
