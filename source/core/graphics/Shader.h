#pragma once

#include <core/type.h>
#include <core/ResourceHandle.h>
#include <vector>
#include <optional>
#include <limits>

namespace core::graphics
{
	class Model;
	class Mesh;
	class Texture;
	class InstanceBuffer;
	class Shader;

/// シェーダーを指すハンドル（解放の後は nullptr。引くときは GraphicsManager::resolve_shader）
using ShaderHandle = core::ResourceHandle< Shader >;

/**
 * 抽象シェーダークラス
 *
 * パラメータ（int・float・vector・color）は名前で設定・取得する。テクスチャは番号（スロット）で設定・取得する
 */
class Shader
{
public:
	using Vector = core::Vector;
	using Color = core::Color;
	using Texture = Texture;

	/**
	 * パラメータの型
	 */
	enum class ParameterType
	{
		INT,
		FLOAT,
		VECTOR,
		COLOR,
	};

	/// 既定値は数（INT・FLOAT）だけ持つ。VECTOR・COLOR の既定値が要るときは default_value を型ごとに持たせる
	/// 各パラメータの情報
	struct ParameterInfo
	{
		ParameterType				type;			// 型
		std::string					name;			// 名前
		std::optional< float_t >	default_value;	// デフォルト値
		float_t						min = std::numeric_limits< float_t >::lowest();	// 最小値
		float_t						max  = std::numeric_limits< float_t >::max();	// 最大値
		std::size_t					offset = 0;		// メモリアドレスのオフセット ( 通常 0 で良い )
	};

	/// 全パラメーターの情報
	using ParameterInfoList = std::vector< ParameterInfo >;

public:
	Shader() { }
	virtual ~Shader() { }

	virtual Shader* clone() const = 0;

	virtual const char_t* get_name() const { return typeid( *this ).name(); }

	virtual void reload() = 0;

	virtual const ParameterInfoList* get_parameter_info_list() const = 0;

	virtual int_t get_int( const char_t* ) const = 0;
	virtual int_t get_int_at( uint_t ) const = 0;
	
	virtual void set_int( const char_t*, int_t ) = 0;
	virtual void set_int_at( uint_t, int_t ) = 0;

	virtual float_t get_float( const char_t* ) const = 0;
	virtual float_t get_float_at( uint_t ) const = 0;
	
	virtual void set_float( const char_t*, float_t ) = 0;
	virtual void set_float_at( uint_t, float_t ) = 0;

	virtual Vector get_vector( const char_t* ) const = 0;
	virtual Vector get_vector_at( uint_t ) const = 0;

	virtual void set_vector( const char_t*, const Vector& ) = 0;
	virtual void set_vector_at( uint_t, const Vector& ) = 0;

	virtual Color get_color( const char_t* ) const = 0;
	virtual Color get_color_at( uint_t ) const = 0;

	virtual void set_color( const char_t*, const Color& ) = 0;
	virtual void set_color_at( uint_t, const Color& ) = 0;

	virtual Texture* get_texture( const char_t* ) = 0;
	virtual Texture* get_texture_at( uint_t ) = 0;

	virtual const Texture* get_texture( const char_t* ) const = 0;
	virtual const Texture* get_texture_at( uint_t ) const = 0;

	virtual void set_texture( const char_t*, Texture* ) = 0;
	virtual void set_texture_at( uint_t, Texture* ) = 0;

	virtual void update() const = 0;
	virtual void bind() const = 0;
	virtual void render_model( const Model* ) const = 0;
	virtual void render( const Mesh*, uint_t ) const = 0;

	// インスタンシング描画 (デフォルトは何もしない)
	virtual void set_texture( Texture* t ) { set_texture_at( 0, t ); }
	virtual void render_instanced( const Mesh*, uint_t, uint_t, const InstanceBuffer* ) const { }

	/**
	 * 自分の見た目のまま render_instanced でまとめて描けるか（core の RenderSystem 用。既定はできない）
	 *
	 * できないシェーダーの物体を RenderSystem がまとめて描くときは、陰影とテクスチャ 1 枚だけの lit_instanced で代わりに描く
	 */
	virtual bool can_render_instanced() const { return false; }

	/**
	 * 同じモデルの物体をまとめて描けるか（物体ごとの定数を、呼ぶ側が結んだ ObjectInstanceBuffer から読む。既定はできない）
	 *
	 * できるシェーダーは render_object_instances を実装し、render と同じ見た目を、物体ごとの定数を入れ物から読んで描く
	 */
	virtual bool can_render_object_instances() const { return false; }

	/// mesh の頂点のまとまり n を instance_count 個まとめて描く（物体ごとの定数は呼ぶ側が ObjectInstanceBuffer で結んでおく）
	virtual void render_object_instances( const Mesh*, uint_t, uint_t ) const { }

	virtual void render_parameter_gui();

protected:
	/// パラメーターの GUI で選んだ画像を読み込む（読み込めないシェーダーは nullptr。以前は core::Service の GraphicsManager から読んでいた）
	virtual Texture* load_texture_from_file( const char_t* ) { return nullptr; }

}; // Shader

} // namespace core::graphics
