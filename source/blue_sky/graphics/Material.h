#pragma once

#include <blue_sky/graphics/TextureSlot.h>

#include <core/graphics/ConstantBuffer.h>
#include <core/graphics/EffectTechnique.h>
#include <core/graphics/GraphicsManager.h>
#include <core/graphics/Shader.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace blue_sky::graphics
{

class GraphicsManager;

/**
 * 材質 : 描き方（technique）1 つと、それに渡す値・画像の組
 *
 * 何を渡せるかは、コンパイル済みのシェーダーから読み取る。シェーダーごとの C++ のクラスは要らない。
 *
 * - 値 : シェーダーに `cbuffer Material : register( b10 ) { float tile = 1.f; };` と書くと、set_float( "tile", 2.f ) で渡せる
 * - 画像 : 名前か番号で渡す。番号はシェーダーの register( tN )。0 番が物の色
 * - カメラ・光・物体の位置などの共通の値は、シェーダーが読むものだけを自動で結ぶ
 * - 「名前_instanced」という technique があれば、同じ形の物をまとめて描くときに使う
 *
 * 同じ描き方で値だけを変えたいときは、clone_shader で複製する（シェーダーそのものは共有する）。
 */
class Material : public core::graphics::Shader
{
public:
	using Mesh				= core::graphics::Mesh;
	using ConstantBuffer	= core::graphics::ConstantBuffer;
	using EffectTechnique	= core::graphics::EffectTechnique;
	using InputLayout		= core::graphics::GraphicsManager::InputLayout;

	/// シェーダーに書く、材質の値の入れ物の名前
	static constexpr const char_t* CONSTANT_BUFFER_NAME = "Material";

private:
	/// technique 1 つと、それに結ぶものの一覧
	struct Technique
	{
		const EffectTechnique*								technique = nullptr;
		const InputLayout*									input_layout = nullptr;
		std::vector< core::graphics::ShaderConstantBuffer >	shared_buffers;			///< 共通の値（カメラ・光・物体など）
		std::vector< core::graphics::ShaderTexture >		textures;				///< この材質が渡す画像
		core::graphics::ShaderStages						value_stages = 0;		///< この材質の値を読む段階
		bool												uses_paper = false;
		bool												uses_shadow_map = false;
	};

	GraphicsManager*						graphics_manager_;
	string_t								technique_name_;
	Technique								single_;		///< 1 個ずつ描くとき
	Technique								instanced_;		///< まとめて描くとき（technique が無ければ空）

	std::vector< core::graphics::ShaderParameter >	parameters_;
	std::vector< std::uint8_t >						values_;			///< 定数バッファと同じ並びの値
	std::vector< std::uint8_t >						default_values_;
	std::unique_ptr< ConstantBuffer >				constant_buffer_;
	mutable bool									is_dirty_ = true;	///< 値を変えてから、まだ GPU に送っていない

	std::vector< TextureSlot >				textures_;		///< 番号ごとの画像
	mutable bool							texture_lost_logged_ = false;

	void setup();
	string_t find_problem() const;		///< 描けない理由（無ければ空）
	Technique make_technique( const string_t& name ) const;

	std::uint8_t* find_value( const char_t* name, bool is_int, int component_count );
	const std::uint8_t* find_value( const char_t* name, bool is_int, int component_count ) const;

	bool is_texture_lost() const;
	void bind( const Technique& ) const;
	void render_with( const Technique&, const std::function< void() >& draw ) const;

	Texture* load_texture_from_file( const char_t* ) override;

public:
	Material( GraphicsManager*, const char_t* technique_name );
	Material( const Material& );

	Material* clone() const override { return new Material( *this ); }

	const char_t* get_name() const override { return technique_name_.c_str(); }

	/// シェーダーを読み直した後に呼ぶ。同じ名前の値は引き継ぐ
	void reload() override;

	const ParameterList& get_parameter_list() const override { return parameters_; }
	void reset_parameter( const char_t* name ) override;

	int_t get_int( const char_t* ) const override;
	void set_int( const char_t*, int_t ) override;
	float_t get_float( const char_t* ) const override;
	void set_float( const char_t*, float_t ) override;
	Vector get_vector( const char_t* ) const override;
	void set_vector( const char_t*, const Vector& ) override;
	Color get_color( const char_t* ) const override;
	void set_color( const char_t*, const Color& ) override;

	Texture* get_texture_at( uint_t n ) const override;
	void set_texture_at( uint_t n, Texture* ) override;
	void set_texture( const char_t* name, Texture* ) override;

	void render( const Mesh*, uint_t n ) const override;
	void render( const std::function< void() >& draw ) const override { render_with( single_, draw ); }

	bool can_render_instanced() const override;
	void render_instanced( const Mesh*, uint_t n, uint_t instance_count, const core::graphics::InstanceBuffer* ) const override;

	bool can_render_object_instances() const override;
	void render_object_instances( const Mesh*, uint_t n, uint_t instance_count ) const override;
};

} // namespace blue_sky::graphics
