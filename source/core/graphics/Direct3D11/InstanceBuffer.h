#pragma once

#include <core/graphics/InstanceBuffer.h>
#include <core/graphics/ShaderSlots.h>
#include <core/graphics/Direct3D11/Direct3D11.h>
#include <vector>

namespace core::graphics::direct_3d_11
{

/**
 * インスタンスバッファ
 *
 * 複数のインスタンスのワールド行列を格納する StructuredBuffer
 */
class InstanceBuffer : public core::graphics::InstanceBuffer
{
public:
	static constexpr size_t INITIAL_CAPACITY = 1024;	///< 初めの大きさ。足りなければ update が広げる

private:
	Direct3D11* direct_3d_;		///< バッファを作る・更新する先（作り手が渡す。以前は Direct3D11 の get_instance() から取っていた）
	ID3D11Buffer* buffer_ = nullptr;
	ID3D11ShaderResourceView* srv_ = nullptr;
	size_t capacity_ = INITIAL_CAPACITY;
	size_t current_count_ = 0;

public:
	explicit InstanceBuffer( Direct3D11* direct_3d )
		: direct_3d_( direct_3d )
	{
		create_buffer();
	}

	~InstanceBuffer()
	{
		DIRECT_X_RELEASE( srv_ );
		DIRECT_X_RELEASE( buffer_ );
	}

	InstanceBuffer( const InstanceBuffer& ) = delete;
	InstanceBuffer& operator=( const InstanceBuffer& ) = delete;

	using Matrix = core::Matrix;

	/**
	 * バッファを作成
	 */
	void create_buffer()
	{
		D3D11_BUFFER_DESC buffer_desc = {};
		buffer_desc.Usage = D3D11_USAGE_DYNAMIC;
		buffer_desc.ByteWidth = static_cast< UINT >( sizeof( Matrix ) * capacity_ );
		buffer_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		buffer_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		buffer_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
		buffer_desc.StructureByteStride = sizeof( Matrix );

		DIRECT_X_FAIL_CHECK( direct_3d_->getDevice()->CreateBuffer( &buffer_desc, nullptr, &buffer_ ) );

		// SRV を作成
		D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc = {};
		srv_desc.Format = DXGI_FORMAT_UNKNOWN;
		srv_desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
		srv_desc.Buffer.FirstElement = 0;
		srv_desc.Buffer.NumElements = static_cast< UINT >( capacity_ );

		DIRECT_X_FAIL_CHECK( direct_3d_->getDevice()->CreateShaderResourceView( buffer_, &srv_desc, &srv_ ) );
	}

	/**
	 * インスタンスデータを更新
	 *
	 * @param matrices ワールド行列の配列
	 * @param count インスタンス数
	 */
	void update( const Matrix* matrices, size_t count ) override
	{
		if ( count == 0 )
		{
			return;
		}

		// 足りなければ広げる（以前は黙って前の中身のまま描き、別の物体の場所に重なって見えた）
		if ( count > capacity_ )
		{
			while ( capacity_ < count ) { capacity_ *= 2; }
			DIRECT_X_RELEASE( srv_ );
			DIRECT_X_RELEASE( buffer_ );
			create_buffer();
		}

		current_count_ = count;

		D3D11_MAPPED_SUBRESOURCE mapped;
		DIRECT_X_FAIL_CHECK( direct_3d_->getImmediateContext()->Map( buffer_, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped ) );

		memcpy( mapped.pData, matrices, sizeof( Matrix ) * count );

		direct_3d_->getImmediateContext()->Unmap( buffer_, 0 );
	}

	/**
	 * 頂点シェーダーにバインド
	 */
	void bind_to_vs() const override
	{
		direct_3d_->getImmediateContext()->VSSetShaderResources( shader_slot::texture::INSTANCE, 1, &srv_ );
	}

	/**
	 * バインドを解除
	 */
	void unbind_from_vs() const override
	{
		ID3D11ShaderResourceView* null_srv = nullptr;
		direct_3d_->getImmediateContext()->VSSetShaderResources( shader_slot::texture::INSTANCE, 1, &null_srv );
	}

	/**
	 * 現在のインスタンス数を取得
	 */
	size_t get_current_count() const override { return current_count_; }

}; // class InstanceBuffer

} // namespace core::graphics::direct_3d_11
