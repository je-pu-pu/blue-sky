#include "pch.h"

#include <blue_sky/chase/ChaseSoundFile.h>

#include <core/sound/DistanceModel.h>

#include <filesystem>

using core::sound::DistanceModel;
using namespace blue_sky::chase_stage;

TEST( DistanceModelTest, 距離が2倍で半分になり_消える手前でなめらかに無音になる )
{
	const DistanceModel m{ 5.f, 60.f, 0.3f, true };
	EXPECT_FLOAT_EQ( m.get_gain( 0.f ), 1.f );
	EXPECT_FLOAT_EQ( m.get_gain( 5.f ), 1.f );
	EXPECT_FLOAT_EQ( m.get_gain( 10.f ), 0.5f );
	EXPECT_FLOAT_EQ( m.get_gain( 20.f ), 0.25f );
	EXPECT_FLOAT_EQ( m.get_gain( 60.f ), 0.f );

	for ( float d = 0.f; d < 70.f; d += 0.5f )
	{
		EXPECT_LE( m.get_gain( d + 0.5f ), m.get_gain( d ) );
		EXPECT_LT( m.get_gain( d ) - m.get_gain( d + 0.5f ), 0.1f ) << "急に変わらない";
	}
}

TEST( DistanceModelTest, 離れた分のこもりは_決めた大きさを超えない )
{
	const DistanceModel m{ 5.f, 60.f, 0.3f, true };
	EXPECT_FLOAT_EQ( m.get_air_muffle( 3.f ), 0.f );
	EXPECT_NEAR( m.get_air_muffle( 32.5f ), 0.15f, 1e-4f );
	EXPECT_FLOAT_EQ( m.get_air_muffle( 100.f ), 0.3f );
	EXPECT_FLOAT_EQ( DistanceModel().get_air_muffle( 40.f ), 0.f ) << "決めなければ、こもらない";
}

TEST( ChaseSoundFileTest, 本物の表には書き間違いが無く_つぶやきは叫びより早く消える )
{
	const auto f = load_sound_file( ( std::filesystem::path( __FILE__ ).parent_path() / "../.." / SOUND_FILE ).string() );
	for ( const auto& w : f.warnings ) { ADD_FAILURE() << w; }
	EXPECT_LT( f.get( "talk" ).silent, f.get( "shout" ).silent );
	EXPECT_LT( f.get( "shout" ).silent, f.get( "gun" ).silent );
}

TEST( ChaseSoundFileTest, 書き間違いは理由を残し_その種類は既定の届き方になる )
{
	const auto f = parse_sound_file( "[talk]\nfull = 3\nsilent = 25\n[shout]\nfull = 9\nsilent = 5\n[tolk]\nfull = 1\nsilent = 2\n", "試し.toml" );
	EXPECT_FLOAT_EQ( f.get( "talk" ).silent, 25.f );
	EXPECT_EQ( f.get( "shout" ), DistanceModel() );
	auto has = [&] ( const char* text ) { return std::any_of( f.warnings.begin(), f.warnings.end(), [&] ( const auto& w ) { return w.find( text ) != std::string::npos; } ); };
	EXPECT_TRUE( has( "試し.toml:4: shout" ) );
	EXPECT_TRUE( has( "tolk" ) );
	EXPECT_FALSE( parse_sound_file( "[talk", "試し.toml" ).warnings.empty() );
	EXPECT_EQ( load_sound_file( "無いファイル.toml" ).get( "talk" ), DistanceModel() );
}
