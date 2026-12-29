#include "pch.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <string>

// 同じ名前空間に同じ名前のコンポーネント・システムを 2 つ書くと、別々の cpp では気づかれないままつながり、動かしたときに落ちる
TEST( ComponentNameTest, コンポーネントとシステムの名前は重ならない )
{
	const auto root = std::filesystem::path( __FILE__ ).parent_path() / "../../blue_sky/ecs";
	const std::regex pattern( R"(^(?:struct|class) (\w+(?:Component|System))\b[^;]*$)" );
	std::map< std::string, std::string > places;

	for ( const auto& entry : std::filesystem::recursive_directory_iterator( root ) )
	{
		if ( entry.path().extension() != ".h" ) { continue; }
		std::ifstream in( entry.path() );
		for ( std::string line; std::getline( in, line ); )
		{
			if ( ! line.empty() && line.back() == '\r' ) { line.pop_back(); }
			std::smatch match;
			if ( ! std::regex_match( line, match, pattern ) ) { continue; }
			const auto [ place, is_new ] = places.emplace( match[ 1 ], entry.path().filename().string() );
			EXPECT_TRUE( is_new ) << match[ 1 ] << " が " << place->second << " と " << entry.path().string() << " にある";
		}
	}
	EXPECT_GT( places.size(), 50u );
}
