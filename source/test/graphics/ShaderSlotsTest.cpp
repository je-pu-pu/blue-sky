#include "pch.h"

// シェーダーのレジスタの番号が、C++（core/graphics/ShaderSlots.h）とシェーダー（media/shader）で食い違わないことのテスト
//
// 食い違っても、エラーにならずに違うデータを読む。番号を変えるときは、両方を直して、ここの表に照らす。

#include <core/graphics/ShaderSlots.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <string>

namespace
{

namespace fs = std::filesystem;
namespace buffer = core::graphics::shader_slot::constant_buffer;
namespace texture = core::graphics::shader_slot::texture;

/// シェーダーでの名前 → C++ の番号。post_effect/ は、同じ名前で別の番号を使う
const std::map< std::string, int > BUFFERS =
{
	{ "GameConstantBuffer",				buffer::GAME },
	{ "FrameConstantBuffer",			buffer::FRAME },
	{ "ObjectConstantBuffer",			buffer::OBJECT },
	{ "MsdfTextConstantBuffer",			buffer::TEXT },
	{ "FrameDrawingConstantBuffer",		buffer::FRAME_DRAWING },
	{ "BoneConstantBuffer",				buffer::BONE },
	{ "ObjectInstanceConstantBuffer",	buffer::OBJECT_INSTANCE_OFFSET },
	{ "StrokeConstantBuffer",			buffer::BRUSH },
	{ "HumanTouchConstantBuffer",		buffer::BRUSH },
	{ "BoxSurfaceConstantBuffer",		buffer::EFFECT },
	{ "HaloConstantBuffer",				buffer::EFFECT },
	{ "ParticleEffectConstantBuffer",	buffer::EFFECT },
	{ "UnicolorConstantBuffer",			buffer::EFFECT },
	{ "ShadowMapConstantBuffer",		buffer::SHADOW_MAP },
	{ "SunShadowConstantBuffer",		buffer::SUN_SHADOW },
	{ "SpriteConstantBuffer",			buffer::SPRITE },
};

/// C++ が番号を名前で指して結ぶ画像と表（ほかの画像は、シェーダーに渡した順の番号で結ぶ）
const std::map< std::string, unsigned int > TEXTURES =
{
	{ "model_texture",				texture::COLOR },
	{ "line_texture",				texture::COLOR },
	{ "msdf_atlas",					texture::COLOR },
	{ "sprite_texture",				texture::COLOR },
	{ "source_texture",				texture::COLOR },
	{ "shadow_texture",				texture::SHADOW_MAP },
	{ "pen_texture",				texture::PEN },
	{ "paper_texture",				texture::PAPER },
	{ "matcap_texture",				texture::MATCAP },
	{ "displacement_texture",		texture::DISPLACEMENT },
	{ "normal_texture",				texture::NORMAL },
	{ "sun_shadow_near_texture",	texture::SUN_SHADOW_NEAR },
	{ "sun_shadow_whole_texture",	texture::SUN_SHADOW_WHOLE },
	{ "InstanceWorldMatrices",		texture::INSTANCE },
	{ "ObjectInstances",			texture::OBJECT_INSTANCE },
	{ "ObjectInstanceIndices",		texture::OBJECT_INSTANCE_INDEX },
};

fs::path get_source_root()
{
	return ( fs::path( __FILE__ ).parent_path() / ".." / ".." ).lexically_normal();
}

std::string read( const fs::path& path )
{
	std::ifstream in( path, std::ios::binary );
	std::stringstream ss;
	ss << in.rdbuf();
	return std::regex_replace( ss.str(), std::regex( "//[^\n]*" ), "" );
}

/// media/shader のシェーダーから、レジスタを使う宣言を全部拾う。found( ファイル, 名前, 種類 'b'／'t', 番号 )
template< typename Function >
void for_each_register( const Function& found )
{
	const auto root = get_source_root() / "media" / "shader";
	static const std::regex declaration( R"((\w+)\s*:\s*register\s*\(\s*([bt])(\d+))" );

	for ( const auto& entry : fs::recursive_directory_iterator( root ) )
	{
		const auto extension = entry.path().extension();
		if ( extension != ".hlsl" && extension != ".fx" ) { continue; }

		const std::string text = read( entry.path() );
		for ( std::sregex_iterator i( text.begin(), text.end(), declaration ), end; i != end; ++i )
		{
			found( fs::relative( entry.path(), root ).generic_string(), ( *i )[ 1 ].str(), ( *i )[ 2 ].str()[ 0 ], std::stoi( ( *i )[ 3 ].str() ) );
		}
	}
}

} // namespace

TEST( ShaderSlotsTest, ConstantBuffersMatchTheShaders )
{
	std::set< std::string > seen;

	for_each_register( [&] ( const std::string& file, const std::string& name, char kind, int number )
	{
		if ( kind != 'b' ) { return; }

		if ( file.rfind( "post_effect/", 0 ) == 0 )
		{
			EXPECT_EQ( number, buffer::POST_EFFECT ) << file << " : " << name;
			return;
		}

		const auto i = BUFFERS.find( name );
		ASSERT_NE( i, BUFFERS.end() ) << file << " : " << name << " が、表に無い";
		EXPECT_EQ( number, i->second ) << file << " : " << name;
		seen.insert( name );
	} );

	for ( const auto& [ name, number ] : BUFFERS ) { EXPECT_TRUE( seen.count( name ) ) << name << " が、シェーダーに無い"; }
}

TEST( ShaderSlotsTest, TexturesMatchTheShaders )
{
	std::set< std::string > seen;

	for_each_register( [&] ( const std::string& file, const std::string& name, char kind, int number )
	{
		if ( kind != 't' ) { return; }

		const auto i = TEXTURES.find( name );
		if ( i != TEXTURES.end() )
		{
			EXPECT_EQ( static_cast< unsigned int >( number ), i->second ) << file << " : " << name;
			seen.insert( name );
			return;
		}

		EXPECT_LT( static_cast< unsigned int >( number ), texture::IMAGE_COUNT ) << file << " : " << name << " が、画像でない番号を使っている";
	} );

	for ( const auto& [ name, number ] : TEXTURES ) { EXPECT_TRUE( seen.count( name ) ) << name << " が、シェーダーに無い"; }
}

/// 番号の直書きが戻らないように : 型の引数・結ぶ関数に、数字を直接書いていないか
TEST( ShaderSlotsTest, NumbersAreWrittenOnlyInTheTable )
{
	static const std::regex literal( R"((bind_texture_to_[vdp]s\([^()]*,\s*\d+\s*\))|(bind_to_[vdp]s\(\s*\d+\s*\))|(ConstantBuffer(Typed|WithData)\s*<[^<>;]*,\s*\d+\s*>)|(public\s+Shader\s*<[^<>;]*,\s*\d+\s*>)|([VP]SSetShaderResources\(\s*[1-9]))" );

	for ( const char* directory : { "core", "blue_sky", "Scene" } )
	{
		for ( const auto& entry : fs::recursive_directory_iterator( get_source_root() / directory ) )
		{
			const auto extension = entry.path().extension();
			if ( extension != ".h" && extension != ".cpp" ) { continue; }

			const std::string text = read( entry.path() );
			for ( std::sregex_iterator i( text.begin(), text.end(), literal ), end; i != end; ++i )
			{
				ADD_FAILURE() << fs::relative( entry.path(), get_source_root() ).generic_string() << " : " << i->str() << "（core/graphics/ShaderSlots.h の名前を使う）";
			}
		}
	}
}
