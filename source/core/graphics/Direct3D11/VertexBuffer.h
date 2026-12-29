#pragma once

#include <core/graphics/Direct3D11/Direct3D11.h>
#include <core/graphics/VertexBuffer.h>

#include <d3d11.h>

#include <cstring>
#include <iostream>

namespace core::graphics::direct_3d_11
{

/**
 * Direct3D 11 の CPU から書き換えられる頂点バッファ（core::graphics::VertexBuffer の実装）
 *
 * 書き換えは前の中身を捨てて書き直す（DYNAMIC + Map(WRITE_DISCARD)）。
 * 制限 : IASetVertexBuffers() で複数の頂点バッファを同時に設定することはできない
 */
class VertexBuffer : public core::graphics::VertexBuffer
{
private:
	Direct3D11*					direct_3d_;		///< バッファを作る・更新する・描く先（作り手が渡す）
	com_ptr< ID3D11Buffer >		buffer_;
	UINT						vertex_size_;	///< 1 頂点の大きさ（バイト）
	size_t						vertex_count_;	///< 置ける頂点の数
	bool						is_static_ = false;	///< 作ったあと書き換えない

public:
	/// 作ったあと書き換えない版（IMMUTABLE）
	VertexBuffer( Direct3D11* direct_3d, size_t vertex_size, size_t vertex_count, const void* vertices )
		: direct_3d_( direct_3d )
		, vertex_size_( static_cast< UINT >( vertex_size ) )
		, vertex_count_( vertex_count )
		, is_static_( true )
	{
		D3D11_BUFFER_DESC buffer_desc = { 0 };

		buffer_desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		buffer_desc.Usage = D3D11_USAGE_IMMUTABLE;
		buffer_desc.ByteWidth = static_cast< UINT >( vertex_size * vertex_count );

		D3D11_SUBRESOURCE_DATA data = { vertices, 0, 0 };

		DIRECT_X_FAIL_CHECK( direct_3d_->getDevice()->CreateBuffer( & buffer_desc, & data, & buffer_ ) );
	}

	VertexBuffer( Direct3D11* direct_3d, size_t vertex_size, size_t vertex_count )
		: direct_3d_( direct_3d )
		, vertex_size_( static_cast< UINT >( vertex_size ) )
		, vertex_count_( vertex_count )
	{
		D3D11_BUFFER_DESC buffer_desc = { 0 };

		buffer_desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		buffer_desc.Usage = D3D11_USAGE_DYNAMIC;
		buffer_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		buffer_desc.ByteWidth = static_cast< UINT >( vertex_size * vertex_count );

		DIRECT_X_FAIL_CHECK( direct_3d_->getDevice()->CreateBuffer( & buffer_desc, nullptr, & buffer_ ) );
	}

	void update( const void* vertices, size_t vertex_count ) override
	{
		if ( is_static_ )
		{
			std::cout << "[VertexBuffer] 書き換えない頂点の置き場に update が呼ばれたので、何もしません" << std::endl;
			return;
		}

		// 置ける数を越えたら切り詰める（assert だけだと Release で範囲を越えて書く）。
		// 毎フレーム呼ばれるので、ログは最初の 1 回だけ（std::cout は GameMain が debug_log へ流す）
		if ( vertex_count > vertex_count_ )
		{
			static bool is_logged = false;

			if ( ! is_logged )
			{
				std::cout << "[VertexBuffer] 置ける頂点の数（" << vertex_count_ << "）を越える " << vertex_count << " 個が渡されたので、切り詰めます" << std::endl;
				is_logged = true;
			}

			vertex_count = vertex_count_;
		}

		D3D11_MAPPED_SUBRESOURCE mapped_subresource;

		DIRECT_X_FAIL_CHECK( direct_3d_->getImmediateContext()->Map( buffer_.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, & mapped_subresource ) );

		if ( vertex_count > 0 )
		{
			std::memcpy( mapped_subresource.pData, vertices, static_cast< size_t >( vertex_size_ ) * vertex_count );
		}

		direct_3d_->getImmediateContext()->Unmap( buffer_.get(), 0 );
	}

	void draw_range( size_t first, size_t vertex_count ) const override
	{
		first = first < vertex_count_ ? first : vertex_count_;
		vertex_count = vertex_count < vertex_count_ - first ? vertex_count : vertex_count_ - first;	// 置ける数を越えて描かない

		UINT stride = vertex_size_;
		UINT offset = 0;

		auto* context = direct_3d_->getImmediateContext();
		ID3D11Buffer* buffer = buffer_.get();

		context->IASetVertexBuffers( 0, 1, & buffer, & stride, & offset );
		context->Draw( static_cast< UINT >( vertex_count ), static_cast< UINT >( first ) );
	}

}; // class VertexBuffer

} // namespace core::graphics::direct_3d_11
