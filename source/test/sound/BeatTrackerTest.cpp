#include "pch.h"

#include <blue_sky/BeatTracker.h>

// ---- 曲の音の強さから拍を見つける（BeatTracker）----

namespace
{

using blue_sky::BeatTracker;

constexpr float FRAME = 1.f / 60.f;

/// 拍の間隔 interval 秒ごとに、0.05 秒だけ音が強くなる曲を seconds 秒流し、拍が来たフレームの数を返す
int play( BeatTracker& tracker, float interval, float seconds )
{
	int beats = 0;

	for ( float t = 0.f; t < seconds; t += FRAME )
	{
		const float in_beat = std::fmod( t, interval );
		beats += tracker.update( in_beat < 0.05f ? 0.4f : 0.1f, FRAME ) ? 1 : 0;
	}

	return beats;
}

} // namespace

TEST( BeatTrackerTest, NoBeatWithoutSound )
{
	BeatTracker tracker;

	EXPECT_EQ( play( tracker, 0.5f, 0.f ), 0 );

	for ( int n = 0; n < 300; ++n )
	{
		EXPECT_FALSE( tracker.update( 0.f, FRAME ) );
	}

	EXPECT_EQ( tracker.get_count(), 0 );
	EXPECT_FLOAT_EQ( tracker.get_progress(), 0.f );
}

TEST( BeatTrackerTest, SteadySoundIsNotBeat )
{
	BeatTracker tracker;

	for ( int n = 0; n < 600; ++n )
	{
		tracker.update( 0.2f, FRAME );
	}

	// 最初に鳴り始めたときだけは拍になり得るが、同じ強さが続くなら後は拍にならない
	EXPECT_LE( tracker.get_count(), 1 );
}

TEST( BeatTrackerTest, FindsBeatsAndLearnsInterval )
{
	BeatTracker tracker;

	// BPM 100（0.6 秒ごと）を 12 秒 : 拍はおよそ 20 回。最初の 1 秒ほどは平均が追いつかないので少し外れてよい
	const int beats = play( tracker, 0.6f, 12.f );

	EXPECT_GE( beats, 17 );
	EXPECT_LE( beats, 21 );
	EXPECT_NEAR( tracker.get_interval(), 0.6f, 0.05f );
}

TEST( BeatTrackerTest, ProgressStartsAtOneAndFallsToZero )
{
	BeatTracker tracker;

	play( tracker, 0.5f, 6.f );

	// 次の拍の頭まで進める
	while ( ! tracker.update( 0.4f, FRAME ) ) {}

	EXPECT_FLOAT_EQ( tracker.get_progress(), 1.f );

	float last = tracker.get_progress();

	for ( int n = 0; n < 20; ++n )
	{
		tracker.update( 0.1f, FRAME );
		EXPECT_LT( tracker.get_progress(), last );
		last = tracker.get_progress();
	}

	for ( int n = 0; n < 60; ++n )
	{
		tracker.update( 0.1f, FRAME );
	}

	EXPECT_FLOAT_EQ( tracker.get_progress(), 0.f );
}

TEST( BeatTrackerTest, IgnoresBeatsTooClose )
{
	BeatTracker tracker;

	// 0.1 秒ごとに強く鳴っても、0.18 秒より詰めては数えない
	const int beats = play( tracker, 0.1f, 6.f );

	EXPECT_LE( beats, static_cast< int >( 6.f / BeatTracker::MIN_INTERVAL ) + 1 );
}
