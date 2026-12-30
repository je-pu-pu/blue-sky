#include "pch.h"

#include <core/sound/OggVorbisFile.h>

#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <vector>

// 同時に開けるファイルは 512 個まで。敵ごとに音を読むシーンでは、それより多くの音を持つ
TEST( OggVorbisFileTest, たくさんの音を同時に持てて_どれも最初から読める )
{
	const auto path = ( std::filesystem::path( __FILE__ ).parent_path() / "../../media/sound/chase-switch.ogg" ).string();
	std::vector< std::unique_ptr< core::sound::OggVorbisFile > > files;
	for ( int i = 0; i < 700; ++i ) { ASSERT_NO_THROW( files.push_back( std::make_unique< core::sound::OggVorbisFile >( path.c_str() ) ) ) << i << " 個目"; }

	const std::size_t size = files.front()->size();
	ASSERT_GT( size, 1000u );
	std::vector< char > first( size ), last( size );
	EXPECT_EQ( files.front()->read( first.data(), size ), size );
	EXPECT_EQ( files.back()->read( last.data(), size ), size );
	EXPECT_EQ( first, last );
}

TEST( OggVorbisFileTest, 無いファイルは例外にする )
{
	EXPECT_ANY_THROW( core::sound::OggVorbisFile( "media/sound/no-such-file.ogg" ) );
}
