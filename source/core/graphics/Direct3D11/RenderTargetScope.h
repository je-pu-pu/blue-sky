#pragma once

#include <core/graphics/RenderTargetScope.h>
#include <core/graphics/Direct3D11/Direct3D11.h>

namespace core::graphics::direct_3d_11
{

/// 描く先・奥行き・範囲を覚え、壊れるときに元へ戻す
class RenderTargetScope : public core::graphics::RenderTargetScope
{
private:
	Direct3D11* direct_3d_;
	com_ptr< ID3D11RenderTargetView > render_target_view_;
	com_ptr< ID3D11DepthStencilView > depth_stencil_view_;
	D3D11_VIEWPORT viewport_ = { };

public:
	explicit RenderTargetScope( Direct3D11* direct_3d )
		: direct_3d_( direct_3d )
	{
		UINT count = 1;
		direct_3d_->getImmediateContext()->OMGetRenderTargets( 1, & render_target_view_, & depth_stencil_view_ );
		direct_3d_->getImmediateContext()->RSGetViewports( & count, & viewport_ );
	}

	~RenderTargetScope() override
	{
		direct_3d_->bind_render_targets( render_target_view_.get(), depth_stencil_view_.get(), viewport_ );
	}

}; // class RenderTargetScope

} // namespace core::graphics::direct_3d_11
