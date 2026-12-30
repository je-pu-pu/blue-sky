#pragma once

#include "Direct3D11.h"
#include <core/graphics/DepthTexture.h>

namespace core::graphics::direct_3d_11
{

/**
 * Direct3D 11 の、奥行きだけを描くテクスチャ（16 ビット・正方形）
 *
 */
class DepthTexture : public graphics::DepthTexture
{
private:
	Direct3D11* direct_3d_;
	uint_t size_;
	com_ptr< ID3D11DepthStencilView > depth_stencil_view_;
	com_ptr< ID3D11ShaderResourceView > shader_resource_view_;

public:
	DepthTexture( Direct3D11* direct_3d, uint_t size );
	~DepthTexture() override;

	uint_t get_size() const override { return size_; }
	void begin_rendering() override;
	void bind_to_ps( uint_t slot ) const override;

}; // class DepthTexture

} // namespace core::graphics::direct_3d_11
