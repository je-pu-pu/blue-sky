#pragma once

#include <d3dcommon.h>
#include <wrl/client.h>

#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>

namespace core::graphics::direct_3d_11
{

/**
 * コンパイル済みのシェーダーをファイルに残し、次の起動で使い回す
 *
 * ファイルの名前は、コンパイルに渡すもの全部（ソース・関数・プロファイル・印・コンパイラの版）から作る。
 * ソースが変われば名前が変わるので、古い結果を使うことは無い。使われなくなったファイルは、しばらく経つと消える。
 * 読めない・書けない・壊れているときは、黙ってコンパイルし直せばよいので、失敗にしない。
 */
class ShaderCache
{
public:
	using Blob = Microsoft::WRL::ComPtr< ID3DBlob >;

private:
	std::filesystem::path directory_;	///< 空なら何もしない

	std::filesystem::path get_path( const std::string& key ) const { return directory_ / ( key + ".cso" ); }

public:
	ShaderCache() = default;

	/// directory に置く（無ければ作る）。長く使われていないファイルを片付ける
	explicit ShaderCache( const std::filesystem::path& directory );

	/// 中身から名前を作る（区切りも混ぜるので、つなげ方の違う組は違う名前になる）
	static std::string make_key( std::initializer_list< std::string_view > );

	/// 残っていれば返す。無ければ・壊れていれば nullptr
	Blob load( const std::string& key ) const;

	void save( const std::string& key, ID3DBlob* ) const;

}; // class ShaderCache

} // namespace core::graphics::direct_3d_11
