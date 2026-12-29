#include "pch.h"

#include <core/sound/MuffleFilter.h>

#include <algorithm>
#include <cmath>

// ---- 障害物の向こうの音のこもり : 高い音ほど削れ、低い音は残り、変わり目で音が飛ばないこと ----

namespace
{

/// 高さ frequency の音を通した後の、大きさの割合
float get_level( float amount, float frequency )
{
	core::sound::MuffleFilter filter;
	filter.set( amount, 44100 );
	float peak = 0.f;
	for ( int i = 0; i < 8820; ++i )
	{
		float l = std::sin( 6.2831853f * frequency * static_cast< float >( i ) / 44100.f ), r = l;
		filter.process( l, r );
		EXPECT_FLOAT_EQ( l, r );
		if ( i > 4410 ) { peak = ( std::max )( peak, std::abs( l ) ); }
	}
	return peak;
}

} // namespace

TEST( MuffleFilterTest, こもりが無ければそのまま通し_大きいほど高い音が削れる )
{
	EXPECT_NEAR( get_level( 0.f, 5000.f ), 1.f, 0.01f );
	EXPECT_LT( get_level( 0.5f, 5000.f ), 0.75f );
	EXPECT_LT( get_level( 1.f, 5000.f ), 0.05f );
	EXPECT_GT( get_level( 1.f, 120.f ), 0.6f ) << "低い音は残る";
}

TEST( MuffleFilterTest, こもりはじめと開けるときに_音が飛ばない )
{
	core::sound::MuffleFilter filter;
	float last = 0.f, jump = 0.f;
	for ( int i = 0; i < 44100; ++i )
	{
		if ( i % 512 == 0 ) { filter.set( std::clamp( std::sin( static_cast< float >( i ) / 44100.f * 6.2831853f ), 0.f, 1.f ), 44100 ); }
		float l = std::sin( 6.2831853f * 200.f * static_cast< float >( i ) / 44100.f ), r = l;
		filter.process( l, r );
		jump = ( std::max )( jump, std::abs( l - last ) );
		last = l;
	}
	EXPECT_LT( jump, 0.06f ) << "元の音の、1 標本での変化は 0.028 まで";
}
