#pragma once

#include <core/type.h>

namespace core::graphics
{

/**
 * 奥行きだけを描き、シェーダーから読むテクスチャ（影の絵）
 *
 */
class DepthTexture
{
public:
	virtual ~DepthTexture() = default;

	/// 1 辺の画素の数
	virtual uint_t get_size() const = 0;

	/// 中身を消し、描く先にする
	virtual void begin_rendering() = 0;

	virtual void bind_to_ps( uint_t slot ) const = 0;

}; // class DepthTexture

} // namespace core::graphics
