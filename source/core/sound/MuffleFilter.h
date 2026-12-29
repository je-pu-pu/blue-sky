#pragma once

#include <cmath>

namespace core::sound
{

/**
 * 障害物の向こうの音を、こもらせる : 高い音を削り、少し小さくする
 *
 * 1 次の低域通過を 2 回。音 1 つごとに持つ。こもりが 0 のときは、元の音をそのまま通す
 */
class MuffleFilter
{
	float rate_ = 1.f, gain_ = 1.f;
	float state_[ 2 ][ 2 ] = {};
	bool  is_open_ = true;

public:
	static constexpr float open_frequency = 18000.f, closed_frequency = 750.f;	///< こもりが 0・1 のとき、残す高さ (Hz)
	static constexpr float closed_gain = 0.7f;									///< こもりが 1 のときの大きさ

	/// @param amount こもり (0..1)
	void set( float amount, int sampling_rate )
	{
		amount = amount < 0.f ? 0.f : amount > 1.f ? 1.f : amount;
		is_open_ = amount <= 0.001f;
		gain_ = 1.f + ( closed_gain - 1.f ) * amount;
		const float frequency = open_frequency * std::pow( closed_frequency / open_frequency, amount );
		rate_ = 1.f - std::exp( -6.2831853f * frequency / static_cast< float >( sampling_rate ) );
	}

	void process( float& left, float& right )
	{
		float* const values[] = { & left, & right };
		for ( int c = 0; c < 2; ++c )
		{
			float& value = * values[ c ];
			if ( is_open_ )    // 次にこもりはじめたとき、音が飛ばないよう、今の値を覚えておく
			{
				state_[ c ][ 0 ] = state_[ c ][ 1 ] = value;
				continue;
			}
			state_[ c ][ 0 ] += ( value - state_[ c ][ 0 ] ) * rate_;
			state_[ c ][ 1 ] += ( state_[ c ][ 0 ] - state_[ c ][ 1 ] ) * rate_;
			value = state_[ c ][ 1 ] * gain_;
		}
	}
};

} // namespace core::sound
