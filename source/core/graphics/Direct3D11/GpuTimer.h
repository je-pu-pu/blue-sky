#pragma once

#include <core/graphics/Direct3D11/Direct3D11.h>

#include <d3d11.h>
#include <wrl/client.h>

#include <thread>
#include <vector>

namespace core::graphics::direct_3d_11
{

/**
 * GPU の仕事の時間を測る（開発用）
 *
 * begin と end の間に積んだ描画の命令を、GPU が始めてから終えるまでの時間。フレームごとに問い合わせを作っておき、
 * 測っている間は答えを待たない（待つと CPU と GPU が足並みをそろえてしまい、測る対象が変わる）。最後に take でまとめて受け取る
 */
class GpuTimer
{
private:
	struct Sample
	{
		Microsoft::WRL::ComPtr< ID3D11Query > disjoint;	///< 時計の速さと、測っている間に速さが変わらなかったか
		Microsoft::WRL::ComPtr< ID3D11Query > begin;
		Microsoft::WRL::ComPtr< ID3D11Query > end;
		bool is_ended = false;
	};

	Direct3D11* direct_3d_;
	std::vector< Sample > samples_;

	Microsoft::WRL::ComPtr< ID3D11Query > create_query( D3D11_QUERY type ) const
	{
		const D3D11_QUERY_DESC desc = { type, 0 };
		Microsoft::WRL::ComPtr< ID3D11Query > query;
		DIRECT_X_FAIL_CHECK( direct_3d_->getDevice()->CreateQuery( & desc, & query ) );
		return query;
	}

	template< typename T >
	bool wait( ID3D11Query* query, T& value ) const
	{
		HRESULT hr;

		while ( ( hr = direct_3d_->getImmediateContext()->GetData( query, & value, sizeof( value ), 0 ) ) == S_FALSE )
		{
			std::this_thread::yield();
		}

		return hr == S_OK;
	}

public:
	explicit GpuTimer( Direct3D11* direct_3d )
		: direct_3d_( direct_3d )
	{ }

	void begin()
	{
		Sample s;
		s.disjoint = create_query( D3D11_QUERY_TIMESTAMP_DISJOINT );
		s.begin = create_query( D3D11_QUERY_TIMESTAMP );
		s.end = create_query( D3D11_QUERY_TIMESTAMP );

		direct_3d_->getImmediateContext()->Begin( s.disjoint.Get() );
		direct_3d_->getImmediateContext()->End( s.begin.Get() );

		samples_.push_back( std::move( s ) );
	}

	void end()
	{
		if ( samples_.empty() || samples_.back().is_ended )
		{
			return;
		}

		direct_3d_->getImmediateContext()->End( samples_.back().end.Get() );
		direct_3d_->getImmediateContext()->End( samples_.back().disjoint.Get() );
		samples_.back().is_ended = true;
	}

	/// 測った時間（ミリ秒）を受け取り、空にする。GPU が終えるまで待つ
	std::vector< double > take()
	{
		std::vector< double > result;

		for ( const auto& s : samples_ )
		{
			D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjoint = { };
			UINT64 begin = 0, end = 0;

			if ( s.is_ended && wait( s.disjoint.Get(), disjoint ) && wait( s.begin.Get(), begin ) && wait( s.end.Get(), end ) && ! disjoint.Disjoint && disjoint.Frequency > 0 )
			{
				result.push_back( static_cast< double >( end - begin ) * 1000.0 / static_cast< double >( disjoint.Frequency ) );
			}
		}

		samples_.clear();
		return result;
	}
};

} // namespace core::graphics::direct_3d_11
