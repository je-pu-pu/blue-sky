#include "Effect.h"
#include "EffectTechnique.h"
#include "EffectStateDesc.h"
#include "Direct3D11.h"
#include "InputLayout.h"

#include <d3dcompiler.h>
#include <d3d11shader.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <thread>

#pragma comment( lib, "d3dcompiler.lib" )

namespace core::graphics::direct_3d_11
{

namespace
{

template< typename T > using ComPtr = Microsoft::WRL::ComPtr< T >;

#ifdef _DEBUG
constexpr UINT COMPILE_FLAGS = D3DCOMPILE_DEBUG;
#else
constexpr UINT COMPILE_FLAGS = 0;
#endif

/// 0 .. count - 1 を、CPU のコアの数だけのスレッドで分けて行う
template< typename Function >
void parallel_for( size_t count, const Function& function )
{
	std::atomic< size_t > next { 0 };
	std::vector< std::jthread > threads( std::min< size_t >( std::max( 1u, std::thread::hardware_concurrency() ), count ) );

	for ( auto& thread : threads )
	{
		thread = std::jthread( [&] { for ( size_t i = next++; i < count; i = next++ ) { function( i ); } } );
	}
}

bool read_file( const std::filesystem::path& path, std::string& out )
{
	std::ifstream in( path, std::ios::binary );

	if ( ! in )
	{
		return false;
	}

	std::ostringstream ss;
	ss << in.rdbuf();
	out = ss.str();

	return true;
}

/**
 * #include を、書いたファイルのあるディレクトリ、共通の部品のディレクトリの順に探す
 *
 * 同じファイルは 1 回だけ読む（2 回目からは空を返す）ので、どのファイルも、要るものを自分で include してよい。
 * D3DPreprocess に渡す。読んだ中身は、プリプロセスが終わるまでこのオブジェクトが持つ。
 */
class IncludeHandler : public ID3DInclude
{
private:
	std::filesystem::path root_directory_;
	std::filesystem::path library_directory_;
	std::set< std::filesystem::path > included_;
	std::map< const void*, std::filesystem::path > directory_of_data_;
	std::vector< std::unique_ptr< std::string > > buffer_list_;

public:
	IncludeHandler( const std::filesystem::path& root_directory, const std::filesystem::path& library_directory )
		: root_directory_( root_directory )
		, library_directory_( library_directory )
	{ }

	HRESULT __stdcall Open( D3D_INCLUDE_TYPE, LPCSTR file_name, LPCVOID parent_data, LPCVOID* data, UINT* bytes ) override
	{
		const auto i = directory_of_data_.find( parent_data );
		const std::filesystem::path directory = i != directory_of_data_.end() ? i->second : root_directory_;

		std::filesystem::path path = ( directory / file_name ).lexically_normal();

		if ( std::error_code error; ! std::filesystem::exists( path, error ) )
		{
			path = ( library_directory_ / file_name ).lexically_normal();
		}

		auto buffer = std::make_unique< std::string >();

		if ( included_.insert( path ).second && ! read_file( path, *buffer ) )
		{
			return E_FAIL;
		}

		*data = buffer->data();
		*bytes = static_cast< UINT >( buffer->size() );

		directory_of_data_[ buffer->data() ] = path.parent_path();
		buffer_list_.push_back( std::move( buffer ) );

		return S_OK;
	}

	HRESULT __stdcall Close( LPCVOID ) override
	{
		return S_OK;	// 中身はプリプロセスの終わりにまとめて解放する
	}
};

std::string blob_to_string( ID3DBlob* blob )
{
	if ( ! blob || blob->GetBufferSize() == 0 )
	{
		return std::string();
	}

	std::string s( static_cast< const char* >( blob->GetBufferPointer() ), blob->GetBufferSize() );

	while ( ! s.empty() && ( s.back() == '\0' || s.back() == '\n' || s.back() == '\r' ) )
	{
		s.pop_back();
	}

	return s;
}

ShaderStages to_shader_stages( effect::ShaderStage stage )
{
	switch ( stage )
	{
		case effect::ShaderStage::VS: return shader_stage::VS;
		case effect::ShaderStage::HS: return shader_stage::HS;
		case effect::ShaderStage::DS: return shader_stage::DS;
		case effect::ShaderStage::GS: return shader_stage::GS;
		case effect::ShaderStage::PS: return shader_stage::PS;
		default: return 0;
	}
}

/// 定数バッファに入っている値の名前・型・位置・初期値を読む
ShaderConstantBuffer read_constant_buffer( ID3D11ShaderReflectionConstantBuffer* reflection )
{
	ShaderConstantBuffer buffer;

	D3D11_SHADER_BUFFER_DESC desc { };
	DIRECT_X_FAIL_CHECK( reflection->GetDesc( & desc ) );

	buffer.default_values.resize( desc.Size );

	for ( UINT n = 0; n < desc.Variables; n++ )
	{
		auto* variable = reflection->GetVariableByIndex( n );

		D3D11_SHADER_VARIABLE_DESC v { };
		D3D11_SHADER_TYPE_DESC type { };
		DIRECT_X_FAIL_CHECK( variable->GetDesc( & v ) );
		DIRECT_X_FAIL_CHECK( variable->GetType()->GetDesc( & type ) );

		if ( v.DefaultValue )
		{
			std::memcpy( buffer.default_values.data() + v.StartOffset, v.DefaultValue, v.Size );
		}

		// 名前で渡せるのは数とベクトルだけ（行列・配列・構造体は、専用の定数バッファで渡す）
		if ( ( type.Class == D3D_SVC_SCALAR || type.Class == D3D_SVC_VECTOR ) && type.Elements == 0 )
		{
			buffer.parameters.push_back( { v.Name, type.Type != D3D_SVT_FLOAT, static_cast< int >( type.Columns ), v.StartOffset } );
		}
	}

	return buffer;
}

/// 頂点シェーダーが頂点から読むものの名前（インスタンスの番号など、GPU が作るものは除く）
std::vector< std::string > read_vertex_elements( ID3D11ShaderReflection* reflection, const D3D11_SHADER_DESC& desc )
{
	std::vector< std::string > list;

	for ( UINT n = 0; n < desc.InputParameters; n++ )
	{
		D3D11_SIGNATURE_PARAMETER_DESC p { };
		DIRECT_X_FAIL_CHECK( reflection->GetInputParameterDesc( n, & p ) );

		if ( const auto name = InputLayout::make_element_name( p.SemanticName, p.SemanticIndex ); name.starts_with( "SV_POSITION" ) || ! name.starts_with( "SV_" ) )
		{
			list.push_back( name );
		}
	}

	std::ranges::sort( list );

	return list;
}

std::string join( const std::vector< std::string >& list )
{
	std::string s;

	for ( const auto& line : list )
	{
		s += line + "\n";
	}

	return s;
}

/// シェーダーを作り、使うサンプラーのスロットをリフレクションで調べる
struct ShaderBuilder
{
	ID3D11Device* device;
	const std::map< std::string, D3D11_SAMPLER_DESC >& sampler_desc_list;
	std::map< std::string, ComPtr< ID3D11SamplerState > > sampler_list;
	std::vector< std::string >& warnings;

	ComPtr< ID3D11SamplerState > get_sampler( const std::string& name )
	{
		if ( auto i = sampler_list.find( name ); i != sampler_list.end() )
		{
			return i->second;
		}

		ComPtr< ID3D11SamplerState > sampler;
		const auto i = sampler_desc_list.find( name );

		if ( i == sampler_desc_list.end() )
		{
			warnings.push_back( "サンプラー " + name + " の状態ブロックがありません（結び付けません）" );
		}
		else
		{
			DIRECT_X_FAIL_CHECK( device->CreateSamplerState( & i->second, & sampler ) );
		}

		sampler_list[ name ] = sampler;

		return sampler;
	}

	std::shared_ptr< EffectShader > build( effect::ShaderStage stage, const effect::ShaderRef& ref, ID3DBlob* code )
	{
		auto shader = std::make_shared< EffectShader >();
		shader->stage = stage;
		shader->byte_code = code;

		const void* p = code->GetBufferPointer();
		const SIZE_T n = code->GetBufferSize();

		switch ( stage )
		{
			case effect::ShaderStage::VS: { ComPtr< ID3D11VertexShader > s; DIRECT_X_FAIL_CHECK( device->CreateVertexShader( p, n, nullptr, & s ) ); shader->object = s; break; }
			case effect::ShaderStage::HS: { ComPtr< ID3D11HullShader > s; DIRECT_X_FAIL_CHECK( device->CreateHullShader( p, n, nullptr, & s ) ); shader->object = s; break; }
			case effect::ShaderStage::DS: { ComPtr< ID3D11DomainShader > s; DIRECT_X_FAIL_CHECK( device->CreateDomainShader( p, n, nullptr, & s ) ); shader->object = s; break; }
			case effect::ShaderStage::GS: { ComPtr< ID3D11GeometryShader > s; DIRECT_X_FAIL_CHECK( device->CreateGeometryShader( p, n, nullptr, & s ) ); shader->object = s; break; }
			case effect::ShaderStage::PS: { ComPtr< ID3D11PixelShader > s; DIRECT_X_FAIL_CHECK( device->CreatePixelShader( p, n, nullptr, & s ) ); shader->object = s; break; }
		}

		shader->interface_of_stage = Effect::read_interface( code, stage );

		ComPtr< ID3D11ShaderReflection > reflection;
		DIRECT_X_FAIL_CHECK( D3DReflect( p, n, __uuidof( ID3D11ShaderReflection ), reinterpret_cast< void** >( reflection.GetAddressOf() ) ) );

		D3D11_SHADER_DESC desc { };
		DIRECT_X_FAIL_CHECK( reflection->GetDesc( & desc ) );

		for ( UINT i = 0; i < desc.BoundResources; i++ )
		{
			D3D11_SHADER_INPUT_BIND_DESC bind { };
			DIRECT_X_FAIL_CHECK( reflection->GetResourceBindingDesc( i, & bind ) );

			if ( bind.Type == D3D_SIT_SAMPLER )
			{
				if ( bind.BindCount != 1 )
				{
					warnings.push_back( ref.key() + ": サンプラーの配列（" + bind.Name + "）には対応していません（先頭だけ結び付けます）" );
				}

				if ( auto sampler = get_sampler( bind.Name ) )
				{
					shader->sampler_list.emplace_back( bind.BindPoint, sampler );
				}
			}
			else if ( bind.Type == D3D_SIT_CBUFFER && std::strcmp( bind.Name, "$Globals" ) == 0 )
			{
				// effect は初期値を入れた $Globals を結び付けていたが、今は何も結び付けない
				warnings.push_back( ref.key() + ": cbuffer に入っていないグローバル変数を使っています（$Globals は結び付けません。static const にするか cbuffer に入れてください）" );
			}
		}

		return shader;
	}
};

} // namespace

Effect::Effect( Direct3D* direct_3d, const std::string& library_directory, const std::filesystem::path& cache_directory )
	: direct_3d_( direct_3d )
	, library_directory_( library_directory )
	, cache_( cache_directory.empty() ? ShaderCache() : ShaderCache( cache_directory ) )
{

}

Effect::~Effect() = default;

std::string Effect::preprocess( const std::string& file_path, const std::string& library_directory )
{
	const std::filesystem::path path( file_path );
	std::string source;

	if ( ! read_file( path, source ) )
	{
		COMMON_THROW_EXCEPTION_MESSAGE( std::string( "エフェクトファイルを開けません : " ) + file_path );
	}

	IncludeHandler include( path.parent_path(), library_directory );
	ComPtr< ID3DBlob > text;
	ComPtr< ID3DBlob > errors;

	const HRESULT hr = D3DPreprocess( source.data(), source.size(), file_path.c_str(), nullptr, & include, & text, & errors );

	if ( FAILED( hr ) )
	{
		const std::string message = blob_to_string( errors.Get() );

		if ( ! message.empty() )
		{
			COMMON_THROW_EXCEPTION_MESSAGE( message );
		}

		DIRECT_X_FAIL_CHECK( hr );
	}

	return blob_to_string( text.Get() );
}

ComPtr< ID3DBlob > Effect::compile_shader( const std::string& source, const char* source_name, const effect::ShaderRef& ref, std::string& message )
{
	ComPtr< ID3DBlob > code;
	ComPtr< ID3DBlob > errors;

	const HRESULT hr = D3DCompile( source.data(), source.size(), source_name, nullptr, nullptr, ref.entry_point.c_str(), ref.profile.c_str(), COMPILE_FLAGS, 0, & code, & errors );

	message = blob_to_string( errors.Get() );

	if ( FAILED( hr ) )
	{
		if ( message.empty() )
		{
			message = "HRESULT " + std::to_string( static_cast< unsigned long >( hr ) );
		}

		return nullptr;
	}

	return code;
}

/// 読んでいる途中のシェーダー 1 つ
struct Effect::LoadingShader
{
	effect::ShaderStage stage;
	effect::ShaderRef ref;
	ComPtr< ID3DBlob > code;
	std::string message;	///< コンパイルの誤り・警告
};

/// 読んでいる途中のファイル 1 つ
struct Effect::LoadingFile
{
	std::string path;
	std::string source_key;									///< include と #define を展開した全文のハッシュ
	effect::ParseResult parsed;
	std::map< std::string, LoadingShader > shader_item_list;	///< 同じシェーダーはパス同士で共有する
	std::string error;										///< 空でなければ失敗
};

void Effect::prepare( LoadingFile& file ) const
{
	try
	{
		const std::string source = preprocess( file.path, library_directory_ );
		file.source_key = ShaderCache::make_key( { source } );

		if ( const auto i = source_key_list_.find( file.path ); i != source_key_list_.end() && i->second == file.source_key )
		{
			return;	// 前に読んだときと同じ
		}

		file.parsed = effect::parse( source );
	}
	catch ( const common::exception< std::string >& e )
	{
		file.error = e.data();
		return;
	}

	if ( ! file.parsed.errors.empty() )
	{
		file.error = join( file.parsed.errors );
		return;
	}

	for ( const auto& technique : file.parsed.techniques )
	{
		for ( const auto& pass : technique.passes )
		{
			for ( size_t n = 0; n < pass.shaders.size(); n++ )
			{
				if ( pass.shaders[ n ] && ! pass.shaders[ n ]->is_null() )
				{
					file.shader_item_list.try_emplace( pass.shaders[ n ]->key(), LoadingShader { static_cast< effect::ShaderStage >( n ), *pass.shaders[ n ] } );
				}
			}
		}
	}
}

/// コンパイル済みのものが残っていれば使い、無ければコンパイルして残す。残っていたら true
bool Effect::compile( LoadingShader& item, const LoadingFile& file ) const
{
	const std::string option = std::to_string( D3D_COMPILER_VERSION ) + ":" + std::to_string( COMPILE_FLAGS );
	const std::string key = ShaderCache::make_key( { file.source_key, file.path, item.ref.entry_point, item.ref.profile, option } );

	item.code = cache_.load( key );

	if ( item.code )
	{
		return true;
	}

	item.code = compile_shader( file.parsed.shader_source, file.path.c_str(), item.ref, item.message );

	// 警告の出たものは残さない（次の起動でも警告が出るように）
	if ( item.code && item.message.empty() )
	{
		cache_.save( key, item.code.Get() );
	}

	return false;
}

/// 全部コンパイルできたファイルの technique を作り、差し替える。できなければ file.error に理由を入れる
void Effect::commit( LoadingFile& file )
{
	// 同じエラー・警告が複数のシェーダーから出る（共通の .hlsl の誤りなど）のでまとめる
	std::map< std::string, std::string > compile_error_list;	// メッセージ → シェーダー
	std::set< std::string > compile_warnings;

	for ( const auto& [ key, item ] : file.shader_item_list )
	{
		if ( ! item.code )
		{
			auto& targets = compile_error_list[ item.message ];
			targets += ( targets.empty() ? "" : ", " ) + key;
		}
		else if ( ! item.message.empty() )
		{
			compile_warnings.insert( item.message );
		}
	}

	for ( const auto& [ message, targets ] : compile_error_list )
	{
		file.error += message + "\n（対象 : " + targets + "）\n";
	}

	for ( const auto& technique : file.parsed.techniques )
	{
		if ( const auto i = file_of_technique_.find( technique.name ); i != file_of_technique_.end() && i->second != file.path )
		{
			file.error += "technique " + technique.name + " は " + i->second + " にもあります（違う名前にしてください）\n";
		}
	}

	if ( ! file.error.empty() )
	{
		return;
	}

	std::vector< std::string > warnings = file.parsed.warnings;

	for ( const auto& w : compile_warnings )
	{
		warnings.push_back( "コンパイルの警告 : " + w );
	}

	// 状態のブロックを desc にする（知らないキーをすべて知らせるため、使われていないものも変換する）
	std::map< std::string, D3D11_BLEND_DESC > blend_desc_list;
	std::map< std::string, D3D11_DEPTH_STENCIL_DESC > depth_stencil_desc_list;
	std::map< std::string, D3D11_RASTERIZER_DESC > rasterizer_desc_list;
	std::map< std::string, D3D11_SAMPLER_DESC > sampler_desc_list;

	for ( const auto& block : file.parsed.state_blocks )
	{
		switch ( block.kind )
		{
			case effect::StateKind::BLEND: blend_desc_list[ block.name ] = make_blend_desc( block, warnings ); break;
			case effect::StateKind::DEPTH_STENCIL: depth_stencil_desc_list[ block.name ] = make_depth_stencil_desc( block, warnings ); break;
			case effect::StateKind::RASTERIZER: rasterizer_desc_list[ block.name ] = make_rasterizer_desc( block, warnings ); break;
			case effect::StateKind::SAMPLER: sampler_desc_list[ block.name ] = make_sampler_desc( block, warnings ); break;
		}
	}

	// シェーダーと状態のオブジェクトを作る
	ID3D11Device* device = direct_3d_->getDevice();

	ShaderBuilder builder { device, sampler_desc_list, { }, warnings };
	std::map< std::string, std::shared_ptr< const EffectShader > > shader_list;

	for ( const auto& [ key, item ] : file.shader_item_list )
	{
		shader_list[ key ] = builder.build( item.stage, item.ref, item.code.Get() );
	}

	std::vector< std::string > errors;

	std::map< std::string, ComPtr< ID3D11BlendState > > blend_state_list;
	std::map< std::string, ComPtr< ID3D11DepthStencilState > > depth_stencil_state_list;
	std::map< std::string, ComPtr< ID3D11RasterizerState > > rasterizer_state_list;

	// 名前から状態オブジェクトを作る（同じ名前は共有する）。名前が空なら NULL（D3D の既定）
	auto get_state = [&] ( auto& state_list, const auto& desc_list, const std::string& name, const char* kind, auto create ) {
		using State = typename std::remove_reference_t< decltype( state_list ) >::mapped_type;

		if ( name.empty() )
		{
			return State();
		}

		if ( auto i = state_list.find( name ); i != state_list.end() )
		{
			return i->second;
		}

		const auto d = desc_list.find( name );

		if ( d == desc_list.end() )
		{
			errors.push_back( std::string( kind ) + " " + name + " がありません" );
			return State();
		}

		State state;
		DIRECT_X_FAIL_CHECK( create( d->second, state ) );
		state_list[ name ] = state;

		return state;
	};

	std::map< std::string, std::vector< EffectPassSetup > > setup_list;

	for ( const auto& technique : file.parsed.techniques )
	{
		auto& pass_setup_list = setup_list[ technique.name ];

		for ( const auto& pass : technique.passes )
		{
			EffectPassSetup setup;

			for ( size_t n = 0; n < pass.shaders.size(); n++ )
			{
				if ( pass.shaders[ n ] )
				{
					setup.shader_list[ n ] = pass.shaders[ n ]->is_null() ? nullptr : shader_list.at( pass.shaders[ n ]->key() );
				}
			}

			if ( pass.blend_state.is_set )
			{
				setup.has_blend_state = true;
				setup.blend_state = get_state( blend_state_list, blend_desc_list, pass.blend_state.name, "BlendState",
					[&] ( const D3D11_BLEND_DESC& d, ComPtr< ID3D11BlendState >& s ) { return device->CreateBlendState( & d, & s ); } );
				setup.blend_factor = pass.blend_factor;
				setup.sample_mask = pass.sample_mask;
			}

			if ( pass.depth_stencil_state.is_set )
			{
				setup.has_depth_stencil_state = true;
				setup.depth_stencil_state = get_state( depth_stencil_state_list, depth_stencil_desc_list, pass.depth_stencil_state.name, "DepthStencilState",
					[&] ( const D3D11_DEPTH_STENCIL_DESC& d, ComPtr< ID3D11DepthStencilState >& s ) { return device->CreateDepthStencilState( & d, & s ); } );
				setup.stencil_ref = pass.stencil_ref;
			}

			if ( pass.rasterizer_state.is_set )
			{
				setup.has_rasterizer_state = true;
				setup.rasterizer_state = get_state( rasterizer_state_list, rasterizer_desc_list, pass.rasterizer_state.name, "RasterizerState",
					[&] ( const D3D11_RASTERIZER_DESC& d, ComPtr< ID3D11RasterizerState >& s ) { return device->CreateRasterizerState( & d, & s ); } );
			}

			pass_setup_list.push_back( std::move( setup ) );
		}
	}

	if ( ! errors.empty() )
	{
		file.error = join( errors );
		return;
	}

	// 複数行の警告（コンパイラのもの）も、ログで探せるように 1 行ずつ印を付ける
	for ( const auto& w : warnings )
	{
		std::istringstream lines( w );
		std::string line;

		while ( std::getline( lines, line ) )
		{
			if ( ! line.empty() && line.back() == '\r' )
			{
				line.pop_back();
			}

			std::cout << "[Effect] 警告 : " << line << std::endl;
		}
	}

	// 成功したので差し替える。technique は、オブジェクトを残したまま中身だけ入れ替える（描画側が持っているポインタを有効なままにする）
	for ( const auto& [ name, path ] : file_of_technique_ )
	{
		if ( path == file.path && ! setup_list.contains( name ) )
		{
			technique_list_.at( name )->rebind( direct_3d_, nullptr );	// ファイルから消えた。何も描かない
		}
	}

	for ( const auto& [ name, setup ] : setup_list )
	{
		file_of_technique_[ name ] = file.path;

		if ( auto& technique = technique_list_[ name ] )
		{
			technique->rebind( direct_3d_, & setup );
		}
		else
		{
			technique = std::make_unique< Technique >( direct_3d_, & setup );
		}
	}

	source_key_list_[ file.path ] = file.source_key;
}

std::vector< std::string > Effect::load( const std::vector< std::string >& path_list )
{
	const auto begin = std::chrono::steady_clock::now();

	std::vector< LoadingFile > file_list( path_list.size() );

	parallel_for( file_list.size(), [&] ( size_t n )
	{
		file_list[ n ].path = path_list[ n ];
		prepare( file_list[ n ] );
	} );

	// 数が多く、1 つずつだと遅いので、全部のファイルのシェーダーをまとめて並列にコンパイルする
	std::vector< std::pair< LoadingFile*, LoadingShader* > > items;

	for ( auto& file : file_list )
	{
		for ( auto& [ key, item ] : file.shader_item_list )
		{
			items.emplace_back( & file, & item );
		}
	}

	std::atomic< int > cached_count { 0 };
	parallel_for( items.size(), [&] ( size_t n ) { cached_count += compile( * items[ n ].second, * items[ n ].first ); } );

	std::vector< std::string > errors;
	int changed_count = 0;

	for ( auto& file : file_list )
	{
		if ( file.error.empty() && ! file.shader_item_list.empty() )
		{
			commit( file );
			++changed_count;
		}

		if ( ! file.error.empty() )
		{
			errors.push_back( file.path + "\n" + file.error );
		}
	}

	const auto milliseconds = std::chrono::duration_cast< std::chrono::milliseconds >( std::chrono::steady_clock::now() - begin ).count();
	std::cout << "[Effect] " << changed_count << " 個のファイルを読みました（シェーダー " << items.size() << " 個。うちコンパイル済みを使ったもの " << cached_count << " 個。" << milliseconds << " ミリ秒）" << std::endl;

	return errors;
}

std::vector< std::string > Effect::find_files( const std::string& directory )
{
	std::vector< std::string > path_list;

	for ( const auto& file : std::filesystem::recursive_directory_iterator( directory ) )
	{
		if ( file.path().extension() == ".fx" )
		{
			path_list.push_back( file.path().generic_string() );
		}
	}

	std::sort( path_list.begin(), path_list.end() );

	return path_list;
}

Effect::Technique* Effect::get_technique( const char* name )
{
	if ( ! name )
	{
		return nullptr;
	}

	// FX11 のグループ付きの名前（"グループ|technique"）。グループは使っていないので | の後ろだけを見る
	const std::string_view full_name = name;
	const auto i = technique_list_.find( std::string( full_name.substr( full_name.rfind( '|' ) + 1 ) ) );

	return i != technique_list_.end() ? i->second.get() : nullptr;
}

TechniqueInterface Effect::read_interface( ID3DBlob* code, effect::ShaderStage stage )
{
	Microsoft::WRL::ComPtr< ID3D11ShaderReflection > reflection;
	DIRECT_X_FAIL_CHECK( D3DReflect( code->GetBufferPointer(), code->GetBufferSize(), IID_PPV_ARGS( & reflection ) ) );

	D3D11_SHADER_DESC desc { };
	DIRECT_X_FAIL_CHECK( reflection->GetDesc( & desc ) );

	TechniqueInterface result;
	const ShaderStages stage_bit = to_shader_stages( stage );

	for ( UINT n = 0; n < desc.BoundResources; n++ )
	{
		D3D11_SHADER_INPUT_BIND_DESC bind { };
		DIRECT_X_FAIL_CHECK( reflection->GetResourceBindingDesc( n, & bind ) );

		if ( bind.Type == D3D_SIT_CBUFFER )
		{
			if ( std::strcmp( bind.Name, "$Globals" ) == 0 ) { continue; }	// 結び付けない（読むときに警告を出す）

			auto buffer = read_constant_buffer( reflection->GetConstantBufferByName( bind.Name ) );
			buffer.name = bind.Name;
			buffer.slot = static_cast< int >( bind.BindPoint );
			buffer.stages = stage_bit;
			result.constant_buffers.push_back( std::move( buffer ) );
		}
		else if ( bind.Type != D3D_SIT_SAMPLER )
		{
			result.textures.push_back( { bind.Name, bind.BindPoint, stage_bit, bind.Dimension == D3D_SRV_DIMENSION_TEXTURE2D } );
		}
	}

	if ( stage == effect::ShaderStage::VS )
	{
		result.vertex_elements = read_vertex_elements( reflection.Get(), desc );
	}
	else if ( stage == effect::ShaderStage::HS )
	{
		result.topology = PrimitiveTopology::PATCH_LIST_3_CONTROL_POINT;
	}
	else if ( stage == effect::ShaderStage::GS )
	{
		switch ( reflection->GetGSInputPrimitive() )
		{
			case D3D_PRIMITIVE_POINT: result.topology = PrimitiveTopology::POINT_LIST; break;
			case D3D_PRIMITIVE_LINE: result.topology = PrimitiveTopology::LINE_LIST; break;
			default: break;
		}
	}

	return result;
}

std::vector< std::string > Effect::get_technique_names() const
{
	std::vector< std::string > names;

	for ( const auto& [ name, technique ] : technique_list_ )
	{
		names.push_back( name );
	}

	std::sort( names.begin(), names.end() );

	return names;
}

} // namespace core::graphics::direct_3d_11
