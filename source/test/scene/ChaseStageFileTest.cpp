#include "pch.h"

#include <blue_sky/chase/ChaseStageLayoutLarge.h>
#include <common/exception.h>

#include <filesystem>

// 100m のステージのファイルの読み方。配置そのものの確かめは ChaseStageLayoutLargeTest

using namespace blue_sky::chase_stage;

namespace
{

StageFile parse( const std::string& body ) { return parse_stage_file( "format = 1\ngate = { north_x = 7, east_z = -21, west_z = 21 }\n" + body, "試し.toml" ); }

bool has_warning( const StageFile& f, const std::string& text )
{
	return std::any_of( f.warnings.begin(), f.warnings.end(), [&] ( const auto& w ) { return w.find( text ) != std::string::npos; } );
}

} // namespace

TEST( ChaseStageFile, 本物のファイルには書き間違いが無い )
{
	const auto f = load_stage_file( ( std::filesystem::path( __FILE__ ).parent_path() / "../.." / LARGE_STAGE_FILE ).string() );
	for ( const auto& w : f.warnings ) { ADD_FAILURE() << w; }
	EXPECT_FALSE( f.buildings.empty() );
	EXPECT_FALSE( f.groups.empty() );
}

TEST( ChaseStageFile, 一行足すだけで_敵も隠れ場所も増やせる )
{
	const std::string base = "building = [ { cell = [ 1, 0 ], levels = [ 1 ], wall = \"south_west\", skin = \"facade\" } ]\n";
	const auto before = make_large_layout( parse( base ) );
	const auto after = make_large_layout( parse( base
		+ "patrol = [ { kind = \"catcher\", points = [ [ -35, -35 ], [ -7, -35 ] ] } ]\n"
		+ "hideout = [ { kind = \"bin\", at = [ -28, -34.25 ], facing = \"north\" } ]\n"
		+ "can = [ { at = [ -28, -45 ], floor = 1 } ]\n" ) );

	EXPECT_TRUE( before.enemies.empty() );
	ASSERT_EQ( after.enemies.size(), 1u );
	EXPECT_EQ( after.enemies[ 0 ].kind, RobotKind::Catcher );
	EXPECT_EQ( after.enemies[ 0 ].patrol.size(), 2u );
	ASSERT_EQ( after.hideouts.size(), before.hideouts.size() + 1 );
	EXPECT_NEAR( after.hideouts.back().exit.z, -34.25f + 1.05f, 0.001f ) << "facing の向きへ出る";
	ASSERT_EQ( after.cans.size(), before.cans.size() + 1 );
	EXPECT_FLOAT_EQ( after.cans.back().y, storey_height ) << "1 階の屋根の上";
}

TEST( ChaseStageFile, 書き間違えた行だけを飛ばし_行の番号と理由を残す )
{
	const auto f = parse(
		"can = [\n"                                            // 3 行目
		"\t{ at = [ 1, 2 ] },\n"
		"\t{ at = [ 1 ] },\n"
		"\t{ floor = 1 },\n"
		"\t{ at = [ 3, 4 ], colour = \"red\" },\n"
		"]\n"
		"hideout = [ { kind = \"box\", at = [ 0, 0 ], facing = \"north\" } ]\n"
		"enemy = 3\n" );

	EXPECT_EQ( f.cans.size(), 2u ) << "知らないキーがあるだけなら、その物は残す";
	EXPECT_TRUE( f.hideouts.empty() );
	EXPECT_EQ( f.warnings.size(), 5u );
	EXPECT_TRUE( has_warning( f, "試し.toml:5: at の書き方が違います" ) );
	EXPECT_TRUE( has_warning( f, "試し.toml:6: at がありません" ) );
	EXPECT_TRUE( has_warning( f, "試し.toml:7: 知らないキー colour" ) );
	EXPECT_TRUE( has_warning( f, "試し.toml:9: kind の書き方が違います（次のどれか : bin" ) );
	EXPECT_TRUE( has_warning( f, "試し.toml:10: 知らないキー enemy" ) );
}

TEST( ChaseStageFile, 建てられない所の建物や_屋根の無い所の見張りは_理由を残して飛ばす )
{
	const auto f = parse(
		"building = [\n"
		"\t{ cell = [ 0, 0 ], levels = [ 1 ], wall = \"south_west\", skin = \"facade\" },\n"
		"\t{ cell = [ 3, 3 ], levels = [ 1 ], wall = \"south_west\", skin = \"facade\" },\n"
		"\t{ cell = [ 1, 0 ], levels = [ 2 ], wall = \"south_west\", skin = \"facade\", stairs = { side = \"north\" } },\n"
		"\t{ cell = [ 5, 1 ], levels = [ 1, 2 ], wall = \"south_east\", skin = \"brick\" },\n"
		"\t{ cell = [ 5, 1 ], levels = [ 1 ], wall = \"south_east\", skin = \"brick\" },\n"
		"]\n"
		"sentry = [ { cell = [ 5, 1 ], level = 3, posts = [ [ 28, -28, 0, 5 ] ] } ]\n" );

	EXPECT_EQ( f.buildings.size(), 1u );
	EXPECT_TRUE( f.sentries.empty() );
	EXPECT_TRUE( has_warning( f, "開始の塔" ) );
	EXPECT_TRUE( has_warning( f, "広場" ) );
	EXPECT_TRUE( has_warning( f, "stairs は" ) );
	EXPECT_TRUE( has_warning( f, "もう建物があります" ) );
	EXPECT_TRUE( has_warning( f, "屋根がありません" ) );
}

TEST( ChaseStageFile, 文法の誤りと_読めない版と_無いファイルは_始められない )
{
	EXPECT_THROW( parse_stage_file( "format = 1\ncan = [ {", "試し.toml" ), common::exception_base );
	EXPECT_THROW( parse_stage_file( "format = 9\n", "試し.toml" ), common::exception_base );
	EXPECT_THROW( load_stage_file( "無いファイル.toml" ), common::exception_base );
}
