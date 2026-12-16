#include "pch.h"

// 中身の型の決まった定数バッファ（core::graphics::ConstantBufferTyped・ConstantBufferWithData）のテスト。
// 型を付けて実装のバッファへ取り次ぐだけなので、偽のバッファに届くことを確かめる

#include "FakeGraphics.h"

#include <core/graphics/ConstantBufferWithData.h>

#include <cstdint>
#include <memory>

using core::graphics::ConstantBuffer;
using core::graphics::ConstantBufferUsage;
using core::graphics::ConstantBufferTyped;
using core::graphics::ConstantBufferWithData;
using test_graphics::FakeConstantBuffer;

namespace
{

struct TestData
{
	float values[ 4 ];
};

constexpr int TEST_SLOT = 3;

} // namespace

/// 置き場所と更新のしかた（usage）は、渡した実装のバッファのものを引き継ぐ
TEST( ConstantBufferTypedTest, 使い方は実装のバッファから引き継ぐ )
{
	ConstantBufferTyped< TestData, TEST_SLOT > dynamic_buffer( std::make_unique< FakeConstantBuffer >( sizeof( TestData ), TEST_SLOT, ConstantBufferUsage::DYNAMIC ) );
	EXPECT_EQ( dynamic_buffer.get_usage(), ConstantBufferUsage::DYNAMIC );

	ConstantBufferTyped< TestData, TEST_SLOT > default_buffer( std::make_unique< FakeConstantBuffer >( sizeof( TestData ), TEST_SLOT, ConstantBufferUsage::DEFAULT ) );
	EXPECT_EQ( default_buffer.get_usage(), ConstantBufferUsage::DEFAULT );

	EXPECT_EQ( ( ConstantBufferTyped< TestData, TEST_SLOT >::SLOT ), TEST_SLOT );
}

/// 型の合う update は、そのまま実装のバッファへ書く。基底の ConstantBuffer* から呼んでも同じく書く
TEST( ConstantBufferTypedTest, 書いた中身が実装のバッファに届く )
{
	auto fake = std::make_unique< FakeConstantBuffer >( sizeof( TestData ), TEST_SLOT, ConstantBufferUsage::DYNAMIC );
	const FakeConstantBuffer* fake_view = fake.get();

	ConstantBufferTyped< TestData, TEST_SLOT > buffer( std::move( fake ) );

	const TestData data = { { 1.f, 2.f, 3.f, 4.f } };
	buffer.update( & data );
	EXPECT_EQ( fake_view->update_count, 1 );
	EXPECT_FLOAT_EQ( fake_view->as< TestData >().values[ 2 ], 3.f );

	const TestData other = { { 5.f, 6.f, 7.f, 8.f } };
	const ConstantBuffer& base = buffer;
	base.update( & other );
	EXPECT_EQ( fake_view->update_count, 2 );
	EXPECT_FLOAT_EQ( fake_view->as< TestData >().values[ 0 ], 5.f );
}

/// data() を書き換えてから update() で送る。16 バイト境界に置く（行列を持つ定数バッファのため）
TEST( ConstantBufferTypedTest, データを持つ版はdataを書き換えてupdateで送る )
{
	auto fake = std::make_unique< FakeConstantBuffer >( sizeof( TestData ), TEST_SLOT, ConstantBufferUsage::DEFAULT );
	const FakeConstantBuffer* fake_view = fake.get();

	auto buffer = std::make_unique< ConstantBufferWithData< TestData, TEST_SLOT > >( std::move( fake ) );
	EXPECT_EQ( reinterpret_cast< std::uintptr_t >( buffer.get() ) % 16, 0u );

	buffer->data().values[ 1 ] = 42.f;
	EXPECT_EQ( fake_view->update_count, 0 );	// 書き換えただけでは送らない

	buffer->update();
	EXPECT_EQ( fake_view->update_count, 1 );
	EXPECT_FLOAT_EQ( fake_view->as< TestData >().values[ 1 ], 42.f );
}
