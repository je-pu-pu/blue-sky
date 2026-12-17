#include "HandCamera.h"

#include <algorithm>

namespace blue_sky::graphics::stroke
{

HandCamera::HandCamera()
{
	static constexpr float_t frequencies[ HAND_COUNT ] = { 16.f, 20.f, 25.f, 32.f };
	static constexpr float_t dampings[ HAND_COUNT ] = { 0.42f, 0.5f, 0.45f, 0.6f };

	for ( int n = 0; n < HAND_COUNT; ++n )
	{
		hands_[ n ].frequency = frequencies[ n ];
		hands_[ n ].damping = dampings[ n ];
	}
}

void HandCamera::update( const Vector& eye, const Vector& front, const Vector& up, float_t elapsed_time )
{
	static constexpr float_t JUMP_DISTANCE = 3.f;	///< 1 フレームでこれより離れたら、追いかけずに移る
	static constexpr float_t STEP = 1.f / 240.f;	///< ばねの計算の刻み（粗いと、速い手が暴れる）

	const std::array< Vector, 3 > target = { eye, front, up };

	for ( auto& hand : hands_ )
	{
		if ( ! is_initialized_ || Vector( eye - hand.value[ 0 ] ).length() > JUMP_DISTANCE )
		{
			hand.value = target;
			hand.velocity.fill( Vector( 0.f, 0.f, 0.f, 0.f ) );
			continue;
		}

		for ( float_t rest = std::min( elapsed_time, 0.1f ); rest > 0.f; rest -= STEP )
		{
			const float_t dt = std::min( rest, STEP );

			for ( size_t n = 0; n < target.size(); ++n )
			{
				const Vector acceleration = Vector( target[ n ] - hand.value[ n ] ) * ( hand.frequency * hand.frequency ) - hand.velocity[ n ] * ( 2.f * hand.damping * hand.frequency );

				hand.velocity[ n ] = hand.velocity[ n ] + acceleration * dt;
				hand.value[ n ] = hand.value[ n ] + hand.velocity[ n ] * dt;
			}
		}
	}

	is_initialized_ = true;
}

Matrix HandCamera::get_view( int n ) const
{
	const auto& v = hands_[ n ].value;
	return Matrix().set_look_at( v[ 0 ], v[ 0 ] + v[ 1 ], v[ 2 ] );
}

} // namespace blue_sky::graphics::stroke