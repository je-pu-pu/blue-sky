#include "pch.h"
#include <core/graphics/EffectParser.h>
#include <core/graphics/Direct3D11/EffectStateDesc.h>
#include <core/graphics/Direct3D11/Effect.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>

using namespace core::graphics;
using namespace core::graphics::effect;

namespace {

size_t stage_index( ShaderStage s ) { return static_cast< size_t >( s ); }

size_t count_lines( const std::string& s ) { return std::count( s.begin(), s.end(), '\n' ); }

bool contains( const std::vector< std::string >& list, const std::string& part )
{
	return std::any_of( list.begin(), list.end(), [&] ( const std::string& s ) { return s.find( part ) != std::string::npos; } );
}

const char* const SIMPLE_EFFECT = R"(
cbuffer A : register( b0 ) { float4 Color; };
Texture2D tex : register( t0 );

SamplerState linear_sampler
{
	Filter = MIN_MAG_MIP_LINEAR; // コメント
	AddressU = Wrap;
};

BlendState Blend
{
	BlendEnable[ 0 ] = True;
	SrcBlend = SRC_ALPHA;
	DestBlend = INV_SRC_ALPHA;
};

float4 vs_main( float4 p : SV_Position ) : SV_Position { return p; }
float4 ps_main( float4 p : SV_Position ) : SV_Target { return tex.Sample( linear_sampler, p.xy ) * Color; }

/*
technique11 commented_out { pass main { } }
*/

technique11 main
{
	pass first
	{
		SetBlendState( Blend, float4( 0.0f, 0.5f, 0.0f, 1.0f ), 0xFFFFFFFF );
		SetDepthStencilState( NoDepth, 3 );

		SetVertexShader( CompileShader( vs_4_0, vs_main() ) );
		SetHullShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_main() ) );

		RASTERIZERSTATE = Default;
	}

	pass second
	{
		SetRasterizerState( NULL );
	}
}
)";

} // namespace

TEST( EffectParserTest, ReadsTechniquePassAndSetters )
{
	const auto r = parse( SIMPLE_EFFECT );

	EXPECT_TRUE( r.errors.empty() );
	EXPECT_TRUE( r.warnings.empty() );
	ASSERT_EQ( r.techniques.size(), 1u );	// コメントの中の technique は読まない

	const auto* t = r.find_technique( "main" );
	ASSERT_NE( t, nullptr );
	ASSERT_EQ( t->passes.size(), 2u );

	const auto& p = t->passes[ 0 ];
	EXPECT_EQ( p.name, "first" );

	EXPECT_TRUE( p.blend_state.is_set );
	EXPECT_EQ( p.blend_state.name, "Blend" );
	EXPECT_FLOAT_EQ( p.blend_factor[ 1 ], 0.5f );
	EXPECT_FLOAT_EQ( p.blend_factor[ 3 ], 1.0f );
	EXPECT_EQ( p.sample_mask, 0xFFFFFFFFu );

	EXPECT_TRUE( p.depth_stencil_state.is_set );
	EXPECT_EQ( p.depth_stencil_state.name, "NoDepth" );
	EXPECT_EQ( p.stencil_ref, 3u );

	// RASTERIZERSTATE = 名前; の書き方（大文字小文字を区別しない）
	EXPECT_TRUE( p.rasterizer_state.is_set );
	EXPECT_EQ( p.rasterizer_state.name, "Default" );

	ASSERT_TRUE( p.shaders[ stage_index( ShaderStage::VS ) ].has_value() );
	EXPECT_EQ( p.shaders[ stage_index( ShaderStage::VS ) ]->profile, "vs_4_0" );
	EXPECT_EQ( p.shaders[ stage_index( ShaderStage::VS ) ]->function, "vs_main" );
	EXPECT_EQ( p.shaders[ stage_index( ShaderStage::VS ) ]->entry_point, "vs_main" );

	// NULL は「外す」、書いていないステージは「触らない」
	ASSERT_TRUE( p.shaders[ stage_index( ShaderStage::HS ) ].has_value() );
	EXPECT_TRUE( p.shaders[ stage_index( ShaderStage::HS ) ]->is_null() );
	EXPECT_FALSE( p.shaders[ stage_index( ShaderStage::DS ) ].has_value() );
	EXPECT_FALSE( p.shaders[ stage_index( ShaderStage::GS ) ].has_value() );

	// 2 つ目のパス : NULL の状態は「D3D の既定に戻す」、書いていない状態は「触らない」
	const auto& p2 = t->passes[ 1 ];
	EXPECT_TRUE( p2.rasterizer_state.is_set );
	EXPECT_TRUE( p2.rasterizer_state.name.empty() );
	EXPECT_FALSE( p2.blend_state.is_set );
	EXPECT_FALSE( p2.shaders[ stage_index( ShaderStage::VS ) ].has_value() );
}

TEST( EffectParserTest, ReadsStateBlocks )
{
	const auto r = parse( SIMPLE_EFFECT );

	const auto* blend = r.find_state_block( StateKind::BLEND, "Blend" );
	ASSERT_NE( blend, nullptr );
	ASSERT_EQ( blend->assignments.size(), 3u );
	EXPECT_EQ( blend->assignments[ 0 ].key, "BlendEnable" );
	EXPECT_EQ( blend->assignments[ 0 ].index, 0 );
	EXPECT_EQ( blend->assignments[ 0 ].value, "True" );
	EXPECT_EQ( blend->assignments[ 1 ].index, -1 );
	EXPECT_EQ( blend->assignments[ 1 ].value, "SRC_ALPHA" );

	const auto* sampler = r.find_state_block( StateKind::SAMPLER, "linear_sampler" );
	ASSERT_NE( sampler, nullptr );
	EXPECT_EQ( sampler->assignments.size(), 2u );	// コメントは読まない
}

TEST( EffectParserTest, ShaderSourceKeepsSamplerDeclarationAndLines )
{
	const std::string source = SIMPLE_EFFECT;
	const auto r = parse( source );

	// 行の位置は変えない（コンパイルエラーの行番号が元のファイルと合うように）
	EXPECT_EQ( count_lines( r.shader_source ), count_lines( source ) );

	// technique と BlendState は消え、SamplerState は宣言だけが残る
	EXPECT_EQ( r.shader_source.find( "technique11 main" ), std::string::npos );
	EXPECT_EQ( r.shader_source.find( "BlendState" ), std::string::npos );
	EXPECT_EQ( r.shader_source.find( "Filter" ), std::string::npos );
	EXPECT_NE( r.shader_source.find( "SamplerState linear_sampler" ), std::string::npos );
	EXPECT_NE( r.shader_source.find( "float4 ps_main" ), std::string::npos );
}

TEST( EffectParserTest, ReportsUnsupportedPassStatement )
{
	const auto r = parse( "technique11 t { pass p { SetComputeShader( NULL ); } }" );

	EXPECT_TRUE( r.errors.empty() );
	EXPECT_TRUE( contains( r.warnings, "SetComputeShader" ) );
}

TEST( EffectParserTest, ReportsUnsupportedShaderExpression )
{
	const auto r = parse( "technique11 t { pass p { SetVertexShader( my_shader_variable ); } }" );

	EXPECT_TRUE( contains( r.errors, "my_shader_variable" ) );
}

TEST( EffectParserTest, GeneratesWrapperForEntryWithArguments )
{
	const std::string source = R"(
float4 ps_tint( uniform bool bright, float4 p : SV_Position, uniform float scale ) : SV_Target
{
	return bright ? p * scale : p;
}

technique11 t
{
	pass a { SetPixelShader( CompileShader( ps_4_0, ps_tint( true, 2.0f ) ) ); }
	pass b { SetPixelShader( CompileShader( ps_4_0, ps_tint( true, 2.0f ) ) ); }
	pass c { SetPixelShader( CompileShader( ps_4_0, ps_tint( false, 1.0f ) ) ); }
}
)";

	const auto r = parse( source );

	ASSERT_TRUE( r.errors.empty() );

	const auto& passes = r.find_technique( "t" )->passes;
	const auto& a = *passes[ 0 ].shaders[ stage_index( ShaderStage::PS ) ];
	const auto& b = *passes[ 1 ].shaders[ stage_index( ShaderStage::PS ) ];
	const auto& c = *passes[ 2 ].shaders[ stage_index( ShaderStage::PS ) ];

	ASSERT_EQ( a.arguments.size(), 2u );
	EXPECT_EQ( a.arguments[ 0 ], "true" );
	EXPECT_EQ( a.arguments[ 1 ], "2.0f" );

	// 同じ引数なら同じラッパーを共有する。違う引数なら別のラッパー
	EXPECT_NE( a.entry_point, "ps_tint" );
	EXPECT_EQ( a.entry_point, b.entry_point );
	EXPECT_NE( a.entry_point, c.entry_point );

	// ラッパーは uniform 以外の引数だけを受け取り、元の関数に値と一緒に渡す
	const size_t w = r.shader_source.find( a.entry_point + "(" );
	ASSERT_NE( w, std::string::npos );

	const std::string wrapper = r.shader_source.substr( w, r.shader_source.find( "}", w ) - w );
	EXPECT_NE( wrapper.find( "float4 p : SV_Position" ), std::string::npos );
	EXPECT_EQ( wrapper.find( "uniform" ), std::string::npos );
	EXPECT_NE( wrapper.find( ": SV_Target" ), std::string::npos );
	EXPECT_NE( wrapper.find( "return ps_tint( ( true ), p, ( 2.0f ) );" ), std::string::npos );
}

TEST( EffectParserTest, ReadsLineDirectiveForLocation )
{
	const auto r = parse( "#line 10 \"common.hlsl\"\ntechnique11 t { pass p { Foo = 1; } }" );

	ASSERT_FALSE( r.warnings.empty() );
	EXPECT_NE( r.warnings[ 0 ].find( "common.hlsl(10)" ), std::string::npos );
}

TEST( EffectParserTest, ParsesNumbers )
{
	double v = 0;

	EXPECT_TRUE( parse_number( "2.f", v ) ); EXPECT_DOUBLE_EQ( v, 2.0 );
	EXPECT_TRUE( parse_number( "0xFFFFFFFF", v ) ); EXPECT_DOUBLE_EQ( v, 4294967295.0 );
	EXPECT_TRUE( parse_number( "-1", v ) ); EXPECT_DOUBLE_EQ( v, -1.0 );
	EXPECT_TRUE( parse_number( "0.5", v ) ); EXPECT_DOUBLE_EQ( v, 0.5 );
	EXPECT_FALSE( parse_number( "ALL", v ) );

	std::array< float, 4 > c { };
	EXPECT_TRUE( parse_float4( "float4( 1.f, 0.5f, 0, 1 )", c ) );
	EXPECT_FLOAT_EQ( c[ 1 ], 0.5f );
	EXPECT_FALSE( parse_float4( "float3( 1, 2, 3 )", c ) );
}

// ----------------------------------------
// 状態の値の変換
// ----------------------------------------

namespace {

StateBlockDesc make_block( StateKind kind, std::vector< std::pair< std::string, std::string > > list )
{
	StateBlockDesc block;
	block.kind = kind;
	block.name = "test";

	for ( auto& [ key, value ] : list )
	{
		StateAssignment a;
		a.key = key;
		a.value = value;
		block.assignments.push_back( a );
	}

	return block;
}

} // namespace

TEST( EffectStateDescTest, BlendState )
{
	auto block = make_block( StateKind::BLEND, { { "BlendEnable", "True" }, { "SrcBlend", "SRC_ALPHA" }, { "DestBlend", "INV_SRC_ALPHA" } } );
	block.assignments[ 0 ].index = 0;

	std::vector< std::string > warnings;
	const auto d = direct_3d_11::make_blend_desc( block, warnings );

	EXPECT_TRUE( warnings.empty() );
	EXPECT_TRUE( d.RenderTarget[ 0 ].BlendEnable );
	EXPECT_EQ( d.RenderTarget[ 0 ].SrcBlend, D3D11_BLEND_SRC_ALPHA );
	EXPECT_EQ( d.RenderTarget[ 0 ].DestBlend, D3D11_BLEND_INV_SRC_ALPHA );

	// 書いていないものは FX11 の既定値
	EXPECT_EQ( d.RenderTarget[ 0 ].SrcBlendAlpha, D3D11_BLEND_ONE );
	EXPECT_EQ( d.RenderTarget[ 0 ].DestBlendAlpha, D3D11_BLEND_ZERO );
	EXPECT_EQ( d.RenderTarget[ 0 ].RenderTargetWriteMask, D3D11_COLOR_WRITE_ENABLE_ALL );
	EXPECT_FALSE( d.RenderTarget[ 1 ].BlendEnable );
}

TEST( EffectStateDescTest, DepthStencilAndRasterizerState )
{
	std::vector< std::string > warnings;

	const auto ds = direct_3d_11::make_depth_stencil_desc( make_block( StateKind::DEPTH_STENCIL, { { "DepthWriteMask", "ZERO" }, { "DepthFunc", "LESS_EQUAL" } } ), warnings );
	EXPECT_TRUE( ds.DepthEnable );
	EXPECT_EQ( ds.DepthWriteMask, D3D11_DEPTH_WRITE_MASK_ZERO );
	EXPECT_EQ( ds.DepthFunc, D3D11_COMPARISON_LESS_EQUAL );

	const auto rs = direct_3d_11::make_rasterizer_desc( make_block( StateKind::RASTERIZER, { { "CullMode", "None" }, { "FILLMODE", "WIREFRAME" }, { "DepthBias", "8.f" }, { "SlopeScaledDepthBias", "2.f" }, { "MultisampleEnable", "True" } } ), warnings );
	EXPECT_EQ( rs.CullMode, D3D11_CULL_NONE );
	EXPECT_EQ( rs.FillMode, D3D11_FILL_WIREFRAME );
	EXPECT_EQ( rs.DepthBias, 8 );
	EXPECT_FLOAT_EQ( rs.SlopeScaledDepthBias, 2.f );
	EXPECT_TRUE( rs.MultisampleEnable );
	EXPECT_TRUE( rs.DepthClipEnable );

	EXPECT_TRUE( warnings.empty() );
}

TEST( EffectStateDescTest, SamplerState )
{
	std::vector< std::string > warnings;

	const auto s = direct_3d_11::make_sampler_desc( make_block( StateKind::SAMPLER, { { "Filter", "ANISOTROPIC" }, { "AddressU", "BORDER" }, { "BorderColor", "float4( 1.f, 1.f, 1.f, 1.f )" }, { "MaxAnisotropy", "2.f" }, { "MaxLOD", "0" } } ), warnings );

	EXPECT_TRUE( warnings.empty() );
	EXPECT_EQ( s.Filter, D3D11_FILTER_ANISOTROPIC );
	EXPECT_EQ( s.AddressU, D3D11_TEXTURE_ADDRESS_BORDER );
	EXPECT_EQ( s.AddressV, D3D11_TEXTURE_ADDRESS_CLAMP );
	EXPECT_FLOAT_EQ( s.BorderColor[ 0 ], 1.f );
	EXPECT_EQ( s.MaxAnisotropy, 2u );
	EXPECT_FLOAT_EQ( s.MaxLOD, 0.f );

	// 書いていなければ FX11 の既定値（MaxAnisotropy 16）
	const auto d = direct_3d_11::make_sampler_desc( make_block( StateKind::SAMPLER, { } ), warnings );
	EXPECT_EQ( d.MaxAnisotropy, 16u );
}

TEST( EffectStateDescTest, ReportsUnknownKeyAndBadValue )
{
	std::vector< std::string > warnings;

	direct_3d_11::make_rasterizer_desc( make_block( StateKind::RASTERIZER, { { "CullMod", "NONE" }, { "FillMode", "DOTTED" } } ), warnings );

	ASSERT_EQ( warnings.size(), 2u );
	EXPECT_TRUE( contains( warnings, "CullMod" ) );
	EXPECT_TRUE( contains( warnings, "DOTTED" ) );
}

// ----------------------------------------
// 実際のシェーダー（media/shader の .fx の全部）
// ----------------------------------------

namespace
{

std::string get_shader_directory()
{
	return ( std::filesystem::path( __FILE__ ).parent_path() / "../../media/shader" ).lexically_normal().string();
}

/// ゲームのシェーダーと、表現の実験室のシェーダーの全部
std::vector< std::string > get_shader_files()
{
	auto files = direct_3d_11::Effect::find_files( get_shader_directory() );
	const auto lab = direct_3d_11::Effect::find_files( ( std::filesystem::path( get_shader_directory() ) / "../lab" ).lexically_normal().string() );
	files.insert( files.end(), lab.begin(), lab.end() );
	return files;
}

/// シェーダーのファイル 1 つを、読んでコンパイルする
class ShaderFileTest : public testing::TestWithParam< std::string >
{
};

} // namespace

TEST_P( ShaderFileTest, ParsesAndCompilesWithoutWarning )
{
	const std::string path = GetParam();
	const auto r = parse( direct_3d_11::Effect::preprocess( path, get_shader_directory() ) );

	EXPECT_TRUE( r.errors.empty() ) << ( r.errors.empty() ? "" : r.errors[ 0 ] );
	EXPECT_TRUE( r.warnings.empty() ) << ( r.warnings.empty() ? "" : r.warnings[ 0 ] );
	EXPECT_FALSE( r.techniques.empty() ) << "technique がありません（部品のファイルなら .hlsl にする）";

	// 状態の値に知らないキー・読めない値が無い
	std::vector< std::string > warnings;

	for ( const auto& block : r.state_blocks )
	{
		switch ( block.kind )
		{
			case StateKind::BLEND: direct_3d_11::make_blend_desc( block, warnings ); break;
			case StateKind::DEPTH_STENCIL: direct_3d_11::make_depth_stencil_desc( block, warnings ); break;
			case StateKind::RASTERIZER: direct_3d_11::make_rasterizer_desc( block, warnings ); break;
			case StateKind::SAMPLER: direct_3d_11::make_sampler_desc( block, warnings ); break;
		}
	}

	EXPECT_TRUE( warnings.empty() ) << ( warnings.empty() ? "" : warnings[ 0 ] );

	std::set< std::string > done;

	for ( const auto& t : r.techniques )
	{
		for ( const auto& p : t.passes )
		{
			// 状態は全部書いてあり（書かないと、直前に描いた物の設定を引き継ぐ）、どれも定義されている
			const auto expect_state = [&] ( const StateRef& state, StateKind kind )
			{
				EXPECT_TRUE( state.is_set ) << t.name;
				EXPECT_NE( r.find_state_block( kind, state.name ), nullptr ) << t.name << " " << state.name;
			};

			expect_state( p.blend_state, StateKind::BLEND );
			expect_state( p.depth_stencil_state, StateKind::DEPTH_STENCIL );
			expect_state( p.rasterizer_state, StateKind::RASTERIZER );

			// すべてのシェーダーが（デバイス無しで）警告なくコンパイルできる
			for ( const auto& s : p.shaders )
			{
				if ( ! s || s->is_null() || ! done.insert( s->key() ).second )
				{
					continue;
				}

				std::string message;
				const auto code = direct_3d_11::Effect::compile_shader( r.shader_source, path.c_str(), *s, message );

				EXPECT_TRUE( code != nullptr ) << s->key() << "\n" << message;
				EXPECT_TRUE( message.empty() ) << s->key() << "\n" << message;
			}
		}
	}
}

INSTANTIATE_TEST_CASE_P( MediaShader, ShaderFileTest, testing::ValuesIn( get_shader_files() ),
	[] ( const testing::TestParamInfo< std::string >& info )
	{
		std::string name = std::filesystem::path( info.param ).lexically_relative( get_shader_directory() ).replace_extension().generic_string();
		std::replace_if( name.begin(), name.end(), [] ( unsigned char c ) { return ! std::isalnum( c ); }, '_' );
		return name;
	} );

TEST( EffectParserTest, TechniqueNamesAreUniqueAndComplete )
{
	std::map< std::string, std::string > file_of_technique;

	for ( const auto& path : get_shader_files() )
	{
		for ( const auto& t : parse( direct_3d_11::Effect::preprocess( path, get_shader_directory() ) ).techniques )
		{
			const auto [ i, is_new ] = file_of_technique.emplace( t.name, path );
			EXPECT_TRUE( is_new ) << t.name << " : " << path << " と " << i->second;
		}
	}

	// エンジンが名前で引く technique がそろっている
	for ( const char* name : { "main", "main_skin", "sprite", "sprite_color", "sprite_premultiplied", "msdf_text", "drawing_point", "drawing_line", "point_sprite", "main2d" } )
	{
		EXPECT_TRUE( file_of_technique.contains( name ) ) << name;
	}
}

// ---- コンパイル済みのシェーダーから、使う物を読み取る（材質が、値と画像を名前で渡すのに使う） ----

namespace
{

core::graphics::TechniqueInterface read_interface( const std::string& source, ShaderStage stage, const char* profile )
{
	ShaderRef ref;
	ref.profile = profile;
	ref.function = ref.entry_point = "f";

	std::string message;
	const auto code = direct_3d_11::Effect::compile_shader( source, "test", ref, message );
	EXPECT_TRUE( code ) << message;

	return code ? direct_3d_11::Effect::read_interface( code.Get(), stage ) : core::graphics::TechniqueInterface();
}

} // namespace

TEST( TechniqueInterfaceTest, ReadsValuesWithDefaults )
{
	const auto r = read_interface(
		"cbuffer Material : register( b10 ) { float4 color = float4( 1.f, 0.5f, 0.f, 1.f ); float tile = 3.f; int count = 7; float unused; };\n"
		"float4 f() : SV_Target { return color * tile * count; }", ShaderStage::PS, "ps_5_0" );

	const auto* buffer = r.find_constant_buffer( "Material" );
	ASSERT_TRUE( buffer );
	EXPECT_EQ( buffer->slot, 10 );
	EXPECT_EQ( buffer->stages, core::graphics::shader_stage::PS );
	ASSERT_EQ( buffer->parameters.size(), 4u );		// 使っていない値も、名前は残る
	EXPECT_EQ( buffer->default_values.size(), 32u );

	EXPECT_EQ( buffer->parameters[ 0 ].name, "color" );
	EXPECT_EQ( buffer->parameters[ 0 ].component_count, 4 );
	EXPECT_EQ( buffer->parameters[ 1 ].name, "tile" );
	EXPECT_FALSE( buffer->parameters[ 1 ].is_int );
	EXPECT_TRUE( buffer->parameters[ 2 ].is_int );

	float tile = 0.f;
	int count = 0;
	std::memcpy( & tile, & buffer->default_values[ buffer->parameters[ 1 ].offset ], sizeof( tile ) );
	std::memcpy( & count, & buffer->default_values[ buffer->parameters[ 2 ].offset ], sizeof( count ) );
	EXPECT_EQ( tile, 3.f );
	EXPECT_EQ( count, 7 );
}

TEST( TechniqueInterfaceTest, ReadsTextures )
{
	const auto r = read_interface(
		"Texture2D wood : register( t1 ); Texture2DMS< float > depth : register( t6 ); Texture2D unused : register( t3 ); SamplerState s;\n"
		"float4 f( float4 p : SV_Position ) : SV_Target { return wood.Sample( s, p.xy ) + depth.Load( int2( p.xy ), 0 ); }", ShaderStage::PS, "ps_5_0" );

	ASSERT_EQ( r.textures.size(), 2u );		// 読まない画像とサンプラーは入らない
	ASSERT_TRUE( r.find_texture( "wood" ) );
	EXPECT_EQ( r.find_texture( "wood" )->slot, 1u );
	EXPECT_TRUE( r.find_texture( "wood" )->is_plain_image );
	ASSERT_TRUE( r.find_texture( "depth" ) );
	EXPECT_FALSE( r.find_texture( "depth" )->is_plain_image );		// 1 画素に標本が複数ある。白い画像で代わりにできない
	EXPECT_TRUE( r.uses_texture_slot( 6 ) );
	EXPECT_FALSE( r.uses_texture_slot( 3 ) );
}

TEST( TechniqueInterfaceTest, ReadsVertexElementsInOrderOfName )
{
	const auto r = read_interface(
		"float4 f( float4 p : SV_POSITION, float2 uv : TEXCOORD0, float3 n : Normal, uint id : SV_InstanceID ) : SV_Position { return p + float4( n, 0 ) + uv.xyxy * id; }", ShaderStage::VS, "vs_5_0" );

	EXPECT_EQ( r.vertex_elements, ( std::vector< std::string >{ "NORMAL0", "SV_POSITION0", "TEXCOORD0" } ) );
	EXPECT_EQ( r.topology, core::graphics::PrimitiveTopology::TRIANGLE_LIST );
}

TEST( TechniqueInterfaceTest, ReadsTopologyFromGeometryShader )
{
	const auto r = read_interface(
		"struct V { float4 p : SV_Position; };\n"
		"[maxvertexcount( 1 )] void f( point V input[ 1 ], inout TriangleStream< V > stream ) { stream.Append( input[ 0 ] ); }", ShaderStage::GS, "gs_5_0" );

	EXPECT_EQ( r.topology, core::graphics::PrimitiveTopology::POINT_LIST );
}
