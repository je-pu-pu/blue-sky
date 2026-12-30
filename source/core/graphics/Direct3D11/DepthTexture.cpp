#include "DepthTexture.h"

#include <common/exception.h>

namespace core::graphics::direct_3d_11
{

DepthTexture::DepthTexture( Direct3D11* direct_3d, uint_t size )
	: direct_3d_( direct_3d )
	, size_( size )
{
	const CD3D11_TEXTURE2D_DESC texture_desc( DXGI_FORMAT_R16_TYPELESS, size, size, 1, 1, D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE );
	com_ptr< ID3D11Texture2D > texture;
	DIRECT_X_FAIL_CHECK( direct_3d_->getDevice()->CreateTexture2D( & texture_desc, nullptr, & texture ) );

	const CD3D11_DEPTH_STENCIL_VIEW_DESC depth_desc( D3D11_DSV_DIMENSION_TEXTURE2D, DXGI_FORMAT_D16_UNORM );
	DIRECT_X_FAIL_CHECK( direct_3d_->getDevice()->CreateDepthStencilView( texture.get(), & depth_desc, & depth_stencil_view_ ) );

	const CD3D11_SHADER_RESOURCE_VIEW_DESC view_desc( D3D11_SRV_DIMENSION_TEXTURE2D, DXGI_FORMAT_R16_UNORM );
	DIRECT_X_FAIL_CHECK( direct_3d_->getDevice()->CreateShaderResourceView( texture.get(), & view_desc, & shader_resource_view_ ) );
}

DepthTexture::~DepthTexture()
{
	// 結んだままだと、使い終わった後も GPU のメモリに残る
	for ( uint_t slot = 0; slot < shader_slot::texture::IMAGE_COUNT; ++slot )
	{
		com_ptr< ID3D11ShaderResourceView > bound;
		direct_3d_->getImmediateContext()->PSGetShaderResources( slot, 1, & bound );
		if ( bound.get() == shader_resource_view_.get() ) { direct_3d_->bind_texture_to_ps( slot, nullptr ); }
	}
}

void DepthTexture::begin_rendering()
{
	direct_3d_->bind_render_targets( nullptr, depth_stencil_view_.get() );    // 読む側に結ばれていれば外れる
	direct_3d_->getImmediateContext()->ClearDepthStencilView( depth_stencil_view_.get(), D3D11_CLEAR_DEPTH, 1.f, 0 );

	const CD3D11_VIEWPORT viewport( 0.f, 0.f, static_cast< float >( size_ ), static_cast< float >( size_ ) );
	direct_3d_->getImmediateContext()->RSSetViewports( 1, & viewport );
}

void DepthTexture::bind_to_ps( uint_t slot ) const
{
	ID3D11ShaderResourceView* const view = shader_resource_view_.get();
	direct_3d_->getImmediateContext()->PSSetShaderResources( slot, 1, & view );
}

} // namespace core::graphics::direct_3d_11
