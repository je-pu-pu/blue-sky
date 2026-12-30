#include "ShaderCache.h"

#include <d3dcompiler.h>
#include <windows.h>

#include <chrono>
#include <cstdint>
#include <cstring>
#include <format>
#include <fstream>

namespace core::graphics::direct_3d_11
{

namespace
{

constexpr auto UNUSED_LIMIT = std::chrono::days( 30 );	///< これより長く使われていないファイルを消す
constexpr auto TOUCH_INTERVAL = std::chrono::days( 1 );	///< 使った印（更新時刻）を付け直す間隔

/// コンパイル済みのシェーダー（DXBC）の先頭。全体の大きさが書いてあるので、書きかけのファイルを見分けられる
struct Header
{
	char magic[ 4 ];
	std::uint32_t checksum[ 4 ];
	std::uint32_t version;
	std::uint32_t size;
};

} // namespace

ShaderCache::ShaderCache( const std::filesystem::path& directory )
	: directory_( directory )
{
	std::error_code error;
	std::filesystem::create_directories( directory_, error );

	if ( error )
	{
		directory_.clear();
		return;
	}

	const auto limit = std::filesystem::file_time_type::clock::now() - UNUSED_LIMIT;

	for ( const auto& file : std::filesystem::directory_iterator( directory_, error ) )
	{
		if ( file.path().extension() == ".cso" && file.last_write_time( error ) < limit )
		{
			std::filesystem::remove( file.path(), error );
		}
	}
}

std::string ShaderCache::make_key( std::initializer_list< std::string_view > parts )
{
	// 128 ビットぶんの FNV-1a（初期値の違う 64 ビットを 2 本）
	std::uint64_t hash[ 2 ] = { 0xcbf29ce484222325ull, 0x84222325cbf29ce4ull };

	const auto add = [&] ( unsigned char c )
	{
		for ( auto& h : hash )
		{
			h = ( h ^ c ) * 0x100000001b3ull;
		}

		hash[ 1 ] ^= hash[ 1 ] >> 29;	// 2 本が同じ偏りにならないように混ぜる
	};

	for ( const auto part : parts )
	{
		for ( const char c : part )
		{
			add( static_cast< unsigned char >( c ) );
		}

		add( 0 );
	}

	return std::format( "{:016x}{:016x}", hash[ 0 ], hash[ 1 ] );
}

ShaderCache::Blob ShaderCache::load( const std::string& key ) const
{
	if ( directory_.empty() )
	{
		return nullptr;
	}

	const auto path = get_path( key );
	std::ifstream in( path, std::ios::binary | std::ios::ate );

	if ( ! in )
	{
		return nullptr;
	}

	const auto size = static_cast< std::size_t >( in.tellg() );
	Blob blob;

	if ( size < sizeof( Header ) || FAILED( D3DCreateBlob( size, & blob ) ) )
	{
		return nullptr;
	}

	in.seekg( 0 );
	in.read( static_cast< char* >( blob->GetBufferPointer() ), static_cast< std::streamsize >( size ) );

	Header header;
	std::memcpy( & header, blob->GetBufferPointer(), sizeof( header ) );

	if ( ! in || std::memcmp( header.magic, "DXBC", 4 ) != 0 || header.size != size )
	{
		return nullptr;
	}

	in.close();

	std::error_code error;
	const auto now = std::filesystem::file_time_type::clock::now();

	if ( now - std::filesystem::last_write_time( path, error ) > TOUCH_INTERVAL )
	{
		std::filesystem::last_write_time( path, now, error );
	}

	return blob;
}

void ShaderCache::save( const std::string& key, ID3DBlob* blob ) const
{
	if ( directory_.empty() )
	{
		return;
	}

	// 別の名前に書いてから本来の名前にする（同時に動いているゲームが、書きかけのファイルを読まないように）
	const auto path = get_path( key );
	auto temporary = path;
	temporary += std::format( ".{}.tmp", GetCurrentProcessId() );

	{
		std::ofstream out( temporary, std::ios::binary );
		out.write( static_cast< const char* >( blob->GetBufferPointer() ), static_cast< std::streamsize >( blob->GetBufferSize() ) );
	}

	std::error_code error;
	std::filesystem::rename( temporary, path, error );

	if ( error )
	{
		std::filesystem::remove( temporary, error );
	}
}

} // namespace core::graphics::direct_3d_11
