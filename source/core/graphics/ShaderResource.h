#pragma once

#include <core/graphics/ShaderStages.h>
#include <type/type.h>

namespace core::graphics
{

/**
 * シェーダーから利用可能なテクスチャのインターフェイス
 *
 */
class ShaderResource
{
public:
	virtual void bind_to_vs( uint_t slot ) const = 0;
    virtual void bind_to_ds( uint_t slot ) const = 0;
	virtual void bind_to_ps( uint_t slot ) const = 0;

	/// 指定した段階にだけ結ぶ（面を分ける数を決める段階・幾何の段階で画像を読むシェーダーは無い）
	void bind( ShaderStages stages, uint_t slot ) const
	{
		if ( stages & shader_stage::VS ) { bind_to_vs( slot ); }
		if ( stages & shader_stage::DS ) { bind_to_ds( slot ); }
		if ( stages & shader_stage::PS ) { bind_to_ps( slot ); }
	}

}; // ShaderResource

} // namespace core::graphics
