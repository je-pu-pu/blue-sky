#pragma once

#include "EffectPass.h"
#include "ShaderCache.h"

#include <core/graphics/EffectParser.h>

#include <d3d11.h>
#include <wrl/client.h>

#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace core::graphics::direct_3d_11
{
	class Direct3D11;
	class EffectTechnique;

/**
 * effect ファイル（.fx）を読んで technique を作る
 *
 * 1. ファイルをプリプロセスし（#include を展開）、EffectParser で technique / pass / 状態のブロックを読む
 * 2. 各パスのシェーダーを D3DCompile でコンパイルする（済んだものは ShaderCache に残し、次から使い回す）
 * 3. 状態のブロックから D3D11 の状態オブジェクトを作る
 * 4. サンプラーは hlsl に register を書いていないので、シェーダーのリフレクションで割り当てられたスロットを調べ、apply() で結び付ける
 *
 * ファイルは 1 つずつ独立している。1 つが書き間違っていても、ほかのファイルは使える。technique の名前は、全部のファイルを通して 1 つだけにする
 */
class Effect
{
public:
	using Direct3D			= Direct3D11;
	using Technique			= EffectTechnique;

private:
	struct LoadingShader;
	struct LoadingFile;

	Direct3D*			direct_3d_;
	std::string			library_directory_;		///< どのファイルからも include できる部品（.hlsl）の置き場所
	ShaderCache			cache_;

	std::unordered_map< std::string, std::unique_ptr< Technique > >	technique_list_;		///< 名前 → technique（一度作ったら消さない）
	std::unordered_map< std::string, std::string >					file_of_technique_;		///< technique の名前 → 書いてあるファイル
	std::unordered_map< std::string, std::string >					source_key_list_;		///< ファイル → 読んだ中身の印（変わっていなければ読み直さない）

	void prepare( LoadingFile& ) const;
	bool compile( LoadingShader&, const LoadingFile& ) const;
	void commit( LoadingFile& );

public:
	/// cache_directory : コンパイル済みのシェーダーを残す所（空なら残さない）
	Effect( Direct3D*, const std::string& library_directory, const std::filesystem::path& cache_directory );
	~Effect();

	/**
	 * エフェクトファイルを読む（読み直しにも使う。中身が変わっていないファイルは飛ばす）
	 *
	 * 読めなかったファイルの理由を返す（全部読めたら空）。そのファイルの technique は、前に読んだもののまま使い続ける。
	 * technique のオブジェクトは残し、中身だけを入れ替えるので、描画側が持っているポインタは読み直しの後も有効。
	 */
	std::vector< std::string > load( const std::vector< std::string >& path_list );

	/// directory の下（中のフォルダーも）の .fx を、名前の順に並べる
	static std::vector< std::string > find_files( const std::string& directory );

	/// technique を名前で引く。無ければ nullptr（"|main" のようなグループ付きの名前は | の後ろを使う）
	Technique* get_technique( const char* name );

	/// 読んだ technique の名前（名前の順）
	std::vector< std::string > get_technique_names() const;

	/// effect ファイルをプリプロセスする（#include を展開し、コメントを除く）。失敗したら例外
	static std::string preprocess( const std::string& file_path, const std::string& library_directory );

	/// シェーダーを 1 つコンパイルする（デバイスは使わない）。失敗したら nullptr を返し、message に理由を入れる。成功しても警告があれば message に入る
	static Microsoft::WRL::ComPtr< ID3DBlob > compile_shader( const std::string& source, const char* source_name, const effect::ShaderRef&, std::string& message );

	/// コンパイル済みのシェーダー 1 つが読むもの（定数バッファ・画像・頂点）を調べる（デバイスは使わない）
	static TechniqueInterface read_interface( ID3DBlob*, effect::ShaderStage );

}; // class Effect

} // namespace core::graphics::direct_3d_11
