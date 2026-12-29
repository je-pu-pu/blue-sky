#include "pch.h"

#include <Scene/ChaseRun.h>

// 走ると息が切れ、休むとまた走れる（追いかけっこ）

namespace run = blue_sky::chase_run;

namespace
{

constexpr float dt = 1.f / 60.f;

/// 走り続けられた時間
float run_until_exhausted( run::Stamina& s )
{
	float time = 0.f;
	do { s.update( true, true, dt ); time += dt; } while ( s.is_running && time < 60.f );
	return time;
}

} // namespace

TEST( ChaseRunTest, 続けて走れるのは決めた時間まで )
{
	run::Stamina s;
	EXPECT_NEAR( run::run_time, run_until_exhausted( s ), 0.1f );
	EXPECT_TRUE( s.is_exhausted );
}

TEST( ChaseRunTest, 息が切れたら_押し続けていても_少し戻るまで走れない )
{
	run::Stamina s;
	run_until_exhausted( s );

	float rest = 0.f;
	while ( ! s.is_running && rest < 60.f ) { s.update( true, true, dt ); rest += dt; }
	EXPECT_NEAR( run::rest_time * run::ready_breath, rest, 0.1f );
}

TEST( ChaseRunTest, 立ち止まると早く戻る )
{
	run::Stamina walking, standing;
	run_until_exhausted( walking );
	run_until_exhausted( standing );
	for ( int i = 0; i < 60; ++i ) { walking.update( false, true, dt ); standing.update( false, false, dt ); }
	EXPECT_GT( standing.breath, walking.breath );
}

TEST( ChaseRunTest, 走れば追ってくる敵より速く_歩けば遅い )
{
	EXPECT_GT( run::run_speed, run::chaser_speed );
	EXPECT_GT( run::loaded_speed, run::chaser_speed );
	EXPECT_LT( run::walk_speed, run::wary_chaser_speed );
}

TEST( ChaseRunTest, しゃがむと_立って歩くよりはっきり遅く_見つかりにくい )
{
	EXPECT_LE( run::crouch_speed, run::walk_speed * 0.5f );
	EXPECT_LE( run::crouch_visibility, 0.6f );
	EXPECT_GT( run::crouch_visibility, 0.f );
}
