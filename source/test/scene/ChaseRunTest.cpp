#include "pch.h"

#include <blue_sky/chase/ChaseRun.h>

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
	EXPECT_LT( run::walk_speed, run::chaser_speed );
}

TEST( ChaseRunTest, しゃがむと_立って歩くよりはっきり遅く_見つかりにくい )
{
	EXPECT_LE( run::crouch_speed, run::walk_speed * 0.5f );
	EXPECT_LE( run::crouch_walk.range, run::stand_walk.range * 0.5f );
}

TEST( ChaseRunTest, 走り出しは敵より遅く_走り続けると敵より速くなり_止まると勢いが消える )
{
	run::Stamina s;
	s.update( true, true, dt );
	EXPECT_LT( s.get_speed( run::run_speed ), run::chaser_speed );
	EXPECT_GT( s.get_speed( run::run_speed ), run::walk_speed );
	for ( float t = 0.f; t < run::run_up_time; t += dt ) { s.update( true, true, dt ); }
	EXPECT_NEAR( s.get_speed( run::run_speed ), run::run_speed, 0.05f );
	EXPECT_NEAR( s.get_speed( run::loaded_speed ), run::loaded_speed, 0.05f );
	for ( float t = 0.f; t < run::run_down_time + dt; t += dt ) { s.update( false, true, dt ); }
	EXPECT_FLOAT_EQ( s.momentum, 0.f );
}

TEST( ChaseRunTest, 見つかりやすさは_しゃがみ止まり_しゃがみ歩き_立ち止まり_歩き_走りの順に大きい )
{
	const run::Exposure order[] = { run::get_exposure( true, false, false ), run::get_exposure( true, true, false ), run::get_exposure( false, false, false ), run::get_exposure( false, true, false ), run::get_exposure( false, true, true ) };
	for ( int i = 1; i < 5; ++i )
	{
		EXPECT_GT( order[ i ].range, order[ i - 1 ].range ) << i;
		EXPECT_GT( order[ i ].gain, order[ i - 1 ].gain ) << i;
	}
	EXPECT_GT( run::get_distance_gain( 0.1f ), run::get_distance_gain( 0.9f ) );
	EXPECT_GT( run::get_distance_gain( 1.f ), 0.f );
}

TEST( ChaseRunTest, けがをすると追う敵から逃げ切れず_深手ならしゃがみ歩きより遅い )
{
	EXPECT_LT( run::hurt_speed, run::walk_speed * 0.7f );
	EXPECT_LT( run::hurt_speed, run::chaser_speed * 0.5f );
	EXPECT_LT( run::deep_speed, run::crouch_speed );
}
