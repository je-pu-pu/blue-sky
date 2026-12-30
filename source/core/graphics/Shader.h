#pragma once

#include <core/graphics/EffectTechnique.h>
#include <core/ResourceHandle.h>
#include <core/type.h>

#include <functional>
#include <vector>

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
 * 物の見た目（描き方と、それに渡す値・画像）の窓口
 *
 * 値（int・float・vector・color）は名前で、画像は番号か名前で渡す。実装は blue_sky::graphics::Material。
 * 何も上書きしなければ、値も画像も持たず、何も描かない。
 */
class Shader
{
public:
	using Vector = core::Vector;
	using Color = core::Color;
	using Texture = Texture;
	using ParameterList = std::vector< ShaderParameter >;

public:
	Shader() { }
	virtual ~Shader() { }

	virtual Shader* clone() const = 0;

	virtual const char_t* get_name() const { return typeid( *this ).name(); }

	/// シェーダーのファイルを読み直した後に呼ぶ
	virtual void reload() { }

	/// 渡せる値の一覧
	virtual const ParameterList& get_parameter_list() const { static const ParameterList empty; return empty; }

	/// 値を、シェーダーに書いてある初期値に戻す
	virtual void reset_parameter( const char_t* ) { }

	virtual int_t get_int( const char_t* ) const { return 0; }
	virtual void set_int( const char_t*, int_t ) { }

	virtual float_t get_float( const char_t* ) const { return 0.f; }
	virtual void set_float( const char_t*, float_t ) { }

	virtual Vector get_vector( const char_t* ) const { return Vector::Zero; }
	virtual void set_vector( const char_t*, const Vector& ) { }

	virtual Color get_color( const char_t* ) const { return Color::Black; }
	virtual void set_color( const char_t*, const Color& ) { }

	/// 画像を渡す。番号は、シェーダーの register( tN )（0 番が物の色）
	virtual Texture* get_texture_at( uint_t ) const { return nullptr; }
	virtual void set_texture_at( uint_t, Texture* ) { }
	virtual void set_texture( const char_t*, Texture* ) { }

	/// mesh の頂点のまとまり n を描く（mesh は結んであること）
	virtual void render( const Mesh*, uint_t ) const { }

	/// 描く準備（シェーダー・値・画像）をして、draw を呼ぶ。Mesh でない頂点（粒子など）を描くとき
	virtual void render( const std::function< void() >& ) const { }

	/// モデルの形の全部を、この見た目で描く
	void render_model( const Model* ) const;

	/**
	 * 自分の見た目のまま render_instanced でまとめて描けるか（core の RenderSystem 用）
	 *
	 * できない物を RenderSystem がまとめて描くときは、陰影とテクスチャ 1 枚だけの見た目で代わりに描く
	 */
	virtual bool can_render_instanced() const { return false; }
	virtual void render_instanced( const Mesh*, uint_t, uint_t, const InstanceBuffer* ) const { }

	/**
	 * 同じモデルの物体をまとめて描けるか（物体ごとの定数を、呼ぶ側が結んだ ObjectInstanceBuffer から読む）
	 *
	 * できるなら render_object_instances で、render と同じ見た目を、物体ごとの定数を入れ物から読んで描く
	 */
	virtual bool can_render_object_instances() const { return false; }

	/// mesh の頂点のまとまり n を instance_count 個まとめて描く（物体ごとの定数は呼ぶ側が ObjectInstanceBuffer で結んでおく）
	virtual void render_object_instances( const Mesh*, uint_t, uint_t ) const { }

	/// 値と画像を変える窓を出す
	void render_parameter_gui();

protected:
	/// 窓で選んだ画像を読み込む（読み込めないなら nullptr）
	virtual Texture* load_texture_from_file( const char_t* ) { return nullptr; }

}; // Shader

} // namespace core::graphics
