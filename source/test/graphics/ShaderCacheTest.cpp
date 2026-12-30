#include "pch.h"

// コンパイル済みのシェーダーを残して使い回す所（core/graphics/Direct3D11/ShaderCache）のテスト

#include <core/graphics/Direct3D11/ShaderCache.h>

#include <d3dcompiler.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

namespace
{

using core::graphics::direct_3d_11::ShaderCache;

class ShaderCacheTest : public testing::Test
{
protected:
	std::filesystem::path directory_ = std::filesystem::temp_directory_path() / "blue-sky-shader-cache-test";

	void SetUp() override { std::filesystem::remove_all( directory_ ); }
	void TearDown() override { std::filesystem::remove_all( directory_ ); }

	static ShaderCache::Blob compile()
	{
		const std::string source = "float4 main() : SV_Target { return 1; }";
		ShaderCache::Blob code;
		D3DCompile( source.data(), source.size(), nullptr, nullptr, nullptr, "main", "ps_5_0", 0, 0, & code, nullptr );
		return code;
	}
};

} // namespace

TEST_F( ShaderCacheTest, KeyDependsOnEveryPart )
{
	EXPECT_EQ( ShaderCache::make_key( { "a", "b" } ), ShaderCache::make_key( { "a", "b" } ) );
	EXPECT_NE( ShaderCache::make_key( { "a", "b" } ), ShaderCache::make_key( { "a", "c" } ) );
	EXPECT_NE( ShaderCache::make_key( { "ab", "c" } ), ShaderCache::make_key( { "a", "bc" } ) );
}

TEST_F( ShaderCacheTest, LoadsWhatWasSaved )
{
	const ShaderCache cache( directory_ );
	const auto code = compile();

	EXPECT_FALSE( cache.load( "key" ) );

	cache.save( "key", code.Get() );
	const auto loaded = cache.load( "key" );

	ASSERT_TRUE( loaded );
	ASSERT_EQ( loaded->GetBufferSize(), code->GetBufferSize() );
	EXPECT_EQ( std::memcmp( loaded->GetBufferPointer(), code->GetBufferPointer(), code->GetBufferSize() ), 0 );
}

TEST_F( ShaderCacheTest, IgnoresBrokenFile )
{
	const ShaderCache cache( directory_ );
	cache.save( "key", compile().Get() );

	const auto path = directory_ / "key.cso";
	std::filesystem::resize_file( path, std::filesystem::file_size( path ) - 1 );

	EXPECT_FALSE( cache.load( "key" ) );
}

TEST_F( ShaderCacheTest, RemovesFilesUnusedForLong )
{
	ShaderCache( directory_ ).save( "old", compile().Get() );
	ShaderCache( directory_ ).save( "new", compile().Get() );

	std::filesystem::last_write_time( directory_ / "old.cso", std::filesystem::file_time_type::clock::now() - std::chrono::days( 40 ) );

	const ShaderCache cache( directory_ );

	EXPECT_FALSE( cache.load( "old" ) );
	EXPECT_TRUE( cache.load( "new" ) );
}

TEST_F( ShaderCacheTest, DoesNothingWithoutDirectory )
{
	const ShaderCache cache;

	cache.save( "key", compile().Get() );
	EXPECT_FALSE( cache.load( "key" ) );
}
