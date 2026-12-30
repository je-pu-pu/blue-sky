#include "pch.h"

// Direct3D 11 を知ってよい場所の決まりのテスト（再発を防ぐ）
//
// 決まり : Direct3D 11 の型・ヘッダ（core/graphics/Direct3D11/*・blue_sky/graphics/Direct3D11/*・d3d11.h・dxgi・ID3D11*・DXGI_*・
// direct_3d_11:: の名前空間）を知ってよいのは、組み立ての根（GameMain。App・Main.cpp も根だが、今は Direct3D を知らない）と描画の実装（Direct3D11 のフォルダ）と、
// 実装を直接試すテストだけ。ゲーム（Scene・blue_sky）も core の抽象（core/graphics の Direct3D11 の外・core/ecs・core/animation など）も知らない。
// source の .h・.cpp を読み、コメントと文字列を除いた中にこれらが出てきたら失敗する。

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;

/// Direct3D 11 を知ってよい場所（source からの相対パス。/ で終わるものはフォルダ）と理由
struct AllowedPlace
{
	const char* path;
	const char* reason;
};

const AllowedPlace ALLOWED_PLACES[] =
{
	{ "core/graphics/Direct3D11/",				"描画の実装（core）" },
	{ "blue_sky/graphics/Direct3D11/",			"描画の実装（ゲーム固有の描画）" },
	{ "blue_sky/GameMain.h",					"組み立ての根（Direct3D を作り、実装を作って抽象の窓口として渡す。ヘッダは前方宣言だけ）" },
	{ "blue_sky/GameMain.cpp",					"組み立ての根" },
	{ "test/graphics/EffectParserTest.cpp",		"実装（Effect の状態の作り方・シェーダーのコンパイル）を直接試すテスト" },
	{ "test/graphics/ShaderCacheTest.cpp",		"実装（コンパイル済みのシェーダーの保存）を直接試すテスト" },
	{ "test/graphics/MsdfFontTest.cpp",			"実装（MSDF の文字の描画）を直接試すテスト" },
	{ "test/graphics/Direct3DBoundaryTest.cpp",	"このテスト（調べる言葉を書いている）" },
};

/// 調べないフォルダ（外のライブラリ・ビルドの出力・素材）
const char* const SKIPPED_DIRECTORIES[] = { "lib", "extern", "packages", ".build", "media", "log", "save", "blender_script" };

fs::path get_source_root()
{
	return ( fs::path( __FILE__ ).parent_path() / ".." / ".." ).lexically_normal();
}

std::string to_relative( const fs::path& path )
{
	return fs::relative( path, get_source_root() ).generic_string();
}

bool is_allowed( const std::string& relative )
{
	return std::any_of( std::begin( ALLOWED_PLACES ), std::end( ALLOWED_PLACES ), [&] ( const AllowedPlace& a )
	{
		const std::string p = a.path;
		return p.back() == '/' ? relative.rfind( p, 0 ) == 0 : relative == p;
	} );
}

/**
 * コメントと文字列・文字の中身を空白に置き換える（行の数は変えない）
 *
 * #include の行の <> と "" はそのまま残す（読むヘッダを調べるため）
 */
bool is_identifier_char( char c )
{
	return std::isalnum( static_cast< unsigned char >( c ) ) || c == '_';
}

/// s[ i ] の ' が数字の区切り（1'000・0xFF'FF）か。直前の語が数字で始まっていれば区切り（L'x' などの文字の前置きは文字で始まる）
bool is_digit_separator( const std::string& s, size_t i )
{
	if ( i == 0 || ! is_identifier_char( s[ i - 1 ] ) )
	{
		return false;
	}

	size_t start = i;
	while ( start > 0 && ( is_identifier_char( s[ start - 1 ] ) || s[ start - 1 ] == '\'' ) )
	{
		--start;
	}

	return std::isdigit( static_cast< unsigned char >( s[ start ] ) ) != 0;
}

/// s[ i ] の R" が生の文字列の始まりか（前置きの L・u・U・u8 も認める。前置きの前は語の切れ目）
bool is_raw_string_start( const std::string& s, size_t i )
{
	if ( s[ i ] != 'R' || i + 1 >= s.size() || s[ i + 1 ] != '"' )
	{
		return false;
	}

	size_t prefix_start = i;

	if ( i >= 2 && s.compare( i - 2, 2, "u8" ) == 0 )
	{
		prefix_start = i - 2;
	}
	else if ( i >= 1 && ( s[ i - 1 ] == 'L' || s[ i - 1 ] == 'u' || s[ i - 1 ] == 'U' ) )
	{
		prefix_start = i - 1;
	}

	return prefix_start == 0 || ! is_identifier_char( s[ prefix_start - 1 ] );
}

std::string strip_comments_and_strings( const std::string& s )
{
	static const std::regex include_line( R"(^#\s*include\b)" );

	std::string out = s;
	size_t i = 0;
	bool line_start = true;
	bool in_include = false;

	auto blank = [&] ( size_t from, size_t to ) { for ( size_t k = from; k < to && k < out.size(); ++k ) { if ( out[ k ] != '\n' ) out[ k ] = ' '; } };

	while ( i < s.size() )
	{
		const char c = s[ i ];

		if ( c == '\n' ) { line_start = true; in_include = false; ++i; continue; }

		if ( line_start && c == '#' )
		{
			const size_t end = s.find( '\n', i );
			const std::string line = s.substr( i, end == std::string::npos ? std::string::npos : end - i );
			in_include = std::regex_search( line, include_line );
		}

		if ( c != ' ' && c != '\t' && c != '\r' ) line_start = false;

		if ( c == '/' && i + 1 < s.size() && s[ i + 1 ] == '/' )
		{
			const size_t end = s.find( '\n', i );
			blank( i, end == std::string::npos ? s.size() : end );
			i = end == std::string::npos ? s.size() : end;
			continue;
		}

		if ( c == '/' && i + 1 < s.size() && s[ i + 1 ] == '*' )
		{
			const size_t end = s.find( "*/", i + 2 );
			const size_t stop = end == std::string::npos ? s.size() : end + 2;
			blank( i, stop );
			i = stop;
			continue;
		}

		if ( is_raw_string_start( s, i ) )
		{
			const size_t open = s.find( '(', i + 2 );
			if ( open != std::string::npos )
			{
				const std::string close = ")" + s.substr( i + 2, open - ( i + 2 ) ) + "\"";
				const size_t end = s.find( close, open + 1 );
				const size_t stop = end == std::string::npos ? s.size() : end + close.size();
				blank( i, stop );
				i = stop;
				continue;
			}
		}

		if ( c == '\'' && is_digit_separator( s, i ) )
		{
			++i;
			continue;
		}

		if ( ( c == '"' || c == '\'' ) && ! in_include )
		{
			size_t k = i + 1;
			while ( k < s.size() && s[ k ] != c && s[ k ] != '\n' )
			{
				k += ( s[ k ] == '\\' ) ? 2 : 1;
			}
			blank( i, std::min( k + 1, s.size() ) );
			i = k + 1;
			continue;
		}

		++i;
	}

	return out;
}

/// Direct3D 11 を知っている印（読むヘッダと、型・名前空間の名前）
///
/// ヘッダ : Direct3D11 のフォルダ・d3d11.h・d3d10・dxgi・d3dcompiler に加え、Direct3D 11 を読み込む外のライブラリ
///          （d3dx11effect.h・DirectXTK・imgui_impl_dx11.h・OVR_CAPI_D3D.h）
const std::regex& get_include_pattern()
{
	static const std::regex r( R"(^\s*#\s*include\s*[<"]([^>"]*(Direct3D11/|d3d1[01]|d3dx|dxgi|d3dcompiler|DirectXTK|imgui_impl_dx|OVR_CAPI_D3D)[^>"]*)[>"])", std::regex::icase );
	return r;
}

/// 名前 : D3D11・D3D10 で始まるもの（ID3D11*・D3D11_*・D3D11CreateDevice・CD3D11_*・ID3DX11*・D3DX11*）・D3D_*・ID3DBlob・ID3DInclude・
///        IDXGI*・DXGI_*・direct_3d_11・Direct3D11・ImGui_ImplDX11*。
/// 前は \b で区切っていたが、CD3D11_ の C や D3D11CreateDevice の続きを取りこぼしたので、語の前後を文字で見る（std::regex に後ろ読みが無いため）
const std::regex& get_name_pattern()
{
	static const std::regex r( R"((?:^|[^A-Za-z0-9_])(C?I?D3DX?1[01]\w*|D3D_\w*|ID3DBlob|ID3DInclude|IDXGI\w*|DXGI_\w*|direct_3d_11|Direct3D11|ImGui_ImplDX11\w*)(?![A-Za-z0-9_]))" );
	return r;
}

struct Finding
{
	std::string place;	///< ファイル:行
	std::string text;	///< その行
};

/// 1 つのファイルの中の印を探す
std::vector< Finding > find_direct3d_usage( const fs::path& path )
{
	std::ifstream in( path, std::ios::binary );
	std::stringstream ss;
	ss << in.rdbuf();
	const std::string original = ss.str();
	const std::string code = strip_comments_and_strings( original );

	std::vector< Finding > findings;
	std::istringstream code_lines( code );
	std::istringstream original_lines( original );
	std::string line, original_line;
	int number = 0;

	while ( std::getline( code_lines, line ) && std::getline( original_lines, original_line ) )
	{
		++number;

		if ( std::regex_search( line, get_include_pattern() ) || std::regex_search( line, get_name_pattern() ) )
		{
			findings.push_back( { to_relative( path ) + ":" + std::to_string( number ), original_line } );
		}
	}

	return findings;
}

/// 調べる .h・.cpp の一覧
std::vector< fs::path > list_source_files()
{
	std::vector< fs::path > files;
	const fs::path root = get_source_root();

	for ( auto it = fs::recursive_directory_iterator( root ); it != fs::recursive_directory_iterator(); ++it )
	{
		const std::string name = it->path().filename().string();

		if ( it->is_directory() )
		{
			if ( it.depth() == 0 && std::find( std::begin( SKIPPED_DIRECTORIES ), std::end( SKIPPED_DIRECTORIES ), name ) != std::end( SKIPPED_DIRECTORIES ) )
			{
				it.disable_recursion_pending();
			}
			continue;
		}

		const std::string ext = it->path().extension().string();

		if ( ext == ".h" || ext == ".cpp" || ext == ".hpp" || ext == ".inl" )
		{
			files.push_back( it->path() );
		}
	}

	return files;
}

} // namespace

TEST( Direct3DBoundaryTest, 決まりの場所の外ではDirect3D11を使わない )
{
	const auto files = list_source_files();
	ASSERT_GT( files.size(), 100u ) << "source のファイルが見つからない : " << get_source_root().string();

	std::vector< Finding > violations;

	for ( const auto& file : files )
	{
		if ( is_allowed( to_relative( file ) ) )
		{
			continue;
		}

		for ( auto& f : find_direct3d_usage( file ) )
		{
			violations.push_back( std::move( f ) );
		}
	}

	std::ostringstream message;
	for ( const auto& v : violations )
	{
		message << v.place << " : " << v.text << '\n';
	}

	EXPECT_TRUE( violations.empty() )
		<< "Direct3D 11 を知ってよい場所（組み立ての根・Direct3D11 のフォルダ・実装を試すテスト）の外で使っている。"
		<< "抽象の窓口（core::graphics の GraphicsManager・Texture・ConstantBufferTyped・VertexBuffer・DebugDraw など）を使うこと\n"
		<< message.str();
}

TEST( Direct3DBoundaryTest, 例外の場所は実際にDirect3D11を使っている )
{
	// 使わなくなった例外を残さない（表が古くなると、決まりがゆるんだままになる）。調べる仕組みが働いていることも確かめる
	const auto files = list_source_files();

	for ( const auto& place : ALLOWED_PLACES )
	{
		const std::string p = place.path;
		bool used = false;

		for ( const auto& file : files )
		{
			const std::string relative = to_relative( file );
			const bool inside = p.back() == '/' ? relative.rfind( p, 0 ) == 0 : relative == p;

			if ( inside && ! find_direct3d_usage( file ).empty() )
			{
				used = true;
				break;
			}
		}

		EXPECT_TRUE( used ) << "例外の場所で Direct3D 11 を使っていない（表から外す）: " << p << "（" << place.reason << "）";
	}
}

TEST( Direct3DBoundaryTest, コメントと文字列の中は数えない )
{
	const std::string code =
		"// ID3D11Device はコメント\n"
		"/* DXGI_FORMAT も\n direct_3d_11 も */\n"
		"const char* s = \"Direct3D11\";\n"
		"auto r = R\"x(D3D11_USAGE)x\";\n"
		"#include <core/graphics/Texture.h>\n"
		"int ok = 0;\n";

	const std::string stripped = strip_comments_and_strings( code );

	EXPECT_FALSE( std::regex_search( stripped, get_name_pattern() ) ) << stripped;
	EXPECT_EQ( std::count( code.begin(), code.end(), '\n' ), std::count( stripped.begin(), stripped.end(), '\n' ) );

	EXPECT_TRUE( std::regex_search( strip_comments_and_strings( "#include <core/graphics/Direct3D11/Texture.h>\n" ), get_include_pattern() ) );
	EXPECT_TRUE( std::regex_search( strip_comments_and_strings( "#include <d3d11.h>\n" ), get_include_pattern() ) );
	EXPECT_TRUE( std::regex_search( strip_comments_and_strings( "ID3D11Texture2D* t = nullptr;\n" ), get_name_pattern() ) );
	EXPECT_TRUE( std::regex_search( strip_comments_and_strings( "core::graphics::direct_3d_11::Texture* t;\n" ), get_name_pattern() ) );
}

TEST( Direct3DBoundaryTest, 外のライブラリのヘッダとD3D11の名前の書き方の違いも見つける )
{
	// 以前の照合では見逃していたもの
	for ( const char* header : { "#include <d3dx11effect.h>\n", "#include <DirectXTK/SpriteBatch.h>\n", "#include <imgui_impl_dx11.h>\n", "#include <OVR_CAPI_D3D.h>\n" } )
	{
		EXPECT_TRUE( std::regex_search( strip_comments_and_strings( header ), get_include_pattern() ) ) << header;
	}

	for ( const char* code : { "D3D11CreateDevice( nullptr );\n", "CD3D11_BUFFER_DESC desc;\n", "ID3DX11Effect* e;\n", "ID3DBlob* b;\n", "ImGui_ImplDX11_Init( d, c );\n" } )
	{
		EXPECT_TRUE( std::regex_search( strip_comments_and_strings( code ), get_name_pattern() ) ) << code;
	}

	// 似ているが Direct3D 11 ではない名前は数えない
	for ( const char* code : { "int my_D3D11_count = 0;\n", "MyID3D11Wrapper w;\n", "core::graphics::Texture* t;\n", "#include <imgui.h>\n" } )
	{
		const std::string stripped = strip_comments_and_strings( code );
		EXPECT_FALSE( std::regex_search( stripped, get_name_pattern() ) || std::regex_search( stripped, get_include_pattern() ) ) << code;
	}
}

TEST( Direct3DBoundaryTest, 数字の区切りと前置きのある生の文字列を読み違えない )
{
	// 数字の区切りの ' を文字の始まりと見ると、その行の残り（D3D11_USAGE）を空白にして見逃す
	EXPECT_TRUE( std::regex_search( strip_comments_and_strings( "int n = 1'000; D3D11_USAGE u;\n" ), get_name_pattern() ) );
	EXPECT_TRUE( std::regex_search( strip_comments_and_strings( "auto m = 0xFF'FF; ID3D11Device* d;\n" ), get_name_pattern() ) );

	// L'x' は文字。数字の区切りと読み違えると、2 つ目の ' から行の残り（ID3D11Device）を空白にして見逃す
	EXPECT_TRUE( std::regex_search( strip_comments_and_strings( "wchar_t c = L'x'; ID3D11Device* d;\n" ), get_name_pattern() ) );
	EXPECT_EQ( strip_comments_and_strings( "c = L'x';\n" ), "c = L   ;\n" );

	// 前置きのある生の文字列。ふつうの文字列と読み違えると、中の " で文字列が終わったと見て、続きの名前を数えてしまう
	for ( const char* code : { "auto a = LR\"(a\"b ID3D11Device)\";\n", "auto b = u8R\"(a\"b DXGI_FORMAT)\";\n", "auto c = uR\"x(a\"b D3D11_USAGE)x\";\n" } )
	{
		EXPECT_FALSE( std::regex_search( strip_comments_and_strings( code ), get_name_pattern() ) ) << code;
	}

	// 逆に、生の文字列の終わりを正しく見つけないと、後ろの本物の名前が文字列に飲まれて見逃す
	EXPECT_TRUE( std::regex_search( strip_comments_and_strings( "auto e = LR\"(\")\"; ID3D11Device* d;\n" ), get_name_pattern() ) );
}
