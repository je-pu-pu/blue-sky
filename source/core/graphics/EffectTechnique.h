#pragma once

#include <core/graphics/PrimitiveTopology.h>
#include <core/graphics/ShaderStages.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace core::graphics
{

class EffectPass;

/// シェーダーに渡す値 1 つ
struct ShaderParameter
{
	std::string	name;
	bool		is_int = false;			///< int・uint・bool なら true。それ以外は float
	int			component_count = 1;	///< 1 : 数、2〜4 : ベクトル・色
	std::size_t	offset = 0;				///< 定数バッファの中の位置（バイト）
};

/// シェーダーが読む定数バッファ 1 つ
struct ShaderConstantBuffer
{
	std::string						name;
	int								slot = 0;
	ShaderStages					stages = 0;			///< 読む段階
	std::vector< ShaderParameter >	parameters;
	std::vector< std::uint8_t >		default_values;		///< シェーダーに書いた初期値（書いていない所は 0）。大きさは定数バッファと同じ
};

/// シェーダーが読む画像・表 1 つ
struct ShaderTexture
{
	std::string		name;
	unsigned int	slot = 0;
	ShaderStages	stages = 0;
	bool			is_plain_image = false;	///< ふつうの画像（Texture2D）か。1 画素に標本が複数ある物・表なら false
};

/**
 * technique を使うのに要るもの（コンパイル済みのシェーダーから読み取る）
 *
 * C++ の側に同じ一覧を書き写さなくてよいように、描く側（blue_sky::graphics::Material）はこれを見て値と画像を渡す。
 */
struct TechniqueInterface
{
	std::vector< ShaderConstantBuffer >	constant_buffers;
	std::vector< ShaderTexture >		textures;
	std::vector< std::string >			vertex_elements;	///< 頂点から読むもの（"SV_POSITION0"・"NORMAL0" など。並びは名前の順）
	PrimitiveTopology					topology = PrimitiveTopology::TRIANGLE_LIST;

	const ShaderConstantBuffer* find_constant_buffer( const std::string& name ) const
	{
		for ( const auto& b : constant_buffers ) { if ( b.name == name ) { return & b; } }
		return nullptr;
	}

	const ShaderTexture* find_texture( const std::string& name ) const
	{
		for ( const auto& t : textures ) { if ( t.name == name ) { return & t; } }
		return nullptr;
	}

	/// slot 番の画像・表を読むか
	bool uses_texture_slot( unsigned int slot ) const
	{
		for ( const auto& t : textures ) { if ( t.slot == slot ) { return true; } }
		return false;
	}
};

class EffectTechnique
{
public:
	using PassList = std::vector< std::unique_ptr< EffectPass > >;

public:
	virtual ~EffectTechnique() { }
	virtual const PassList& get_pass_list() const = 0;
	virtual const TechniqueInterface& get_interface() const = 0;
};

} // namespace core::graphics
