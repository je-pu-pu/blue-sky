#include "BrushTile.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace blue_sky::graphics::stroke
{

// 起動した後の 1 回だけだが、Debug ビルドでも待たせないように、ここだけは最適化する
#if defined( _MSC_VER ) && defined( _DEBUG )
#pragma runtime_checks( "", off )
#pragma optimize( "gt", on )
#endif

namespace
{

float fraction( float v )
{
	return v - std::floor( v );
}

float hash( float x, float y )
{
	float a = fraction( x * 0.1031f ), b = fraction( y * 0.1031f ), c = a;
	const float d = a * ( b + 33.33f ) + b * ( c + 33.33f ) + c * ( a + 33.33f );
	a += d; b += d; c += d;

	return fraction( ( a + b ) * c );
}

float smooth( float from, float to, float v )
{
	const float t = std::clamp( ( v - from ) / ( to - from ), 0.f, 1.f );
	return t * t * ( 3.f - 2.f * t );
}

float value_noise( float x, float y )
{
	const float ix = std::floor( x ), iy = std::floor( y );
	const float u = smooth( 0.f, 1.f, x - ix ), v = smooth( 0.f, 1.f, y - iy );
	const float top = hash( ix, iy ) + ( hash( ix + 1.f, iy ) - hash( ix, iy ) ) * u;
	const float bottom = hash( ix, iy + 1.f ) + ( hash( ix + 1.f, iy + 1.f ) - hash( ix, iy + 1.f ) ) * u;

	return top + ( bottom - top ) * v;
}

int wrap( int v, int size )
{
	return ( v % size + size ) % size;
}

int floor_divide( int v, int size )
{
	return ( v - wrap( v, size ) ) / size;
}

std::uint8_t to_byte( float v )
{
	return static_cast< std::uint8_t >( std::lround( std::clamp( v, 0.f, 1.f ) * 255.f ) );
}

} // namespace

BrushTile BrushTile::build()
{
	BrushTile tile;
	tile.pixels.assign( static_cast< std::size_t >( WIDTH ) * HEIGHT * 4, 0 );

	std::mt19937 engine( 20121218 );
	std::uniform_real_distribution< float > unit( 0.f, 1.f );

	struct Brush
	{
		int column, row;
		float h1, h2, order;
	};

	std::vector< Brush > brushes;

	for ( int row = 0; row < ROWS; ++row )
	{
		for ( int column = 0; column < COLUMNS; ++column )
		{
			brushes.push_back( { column, row, unit( engine ), unit( engine ), unit( engine ) } );
		}
	}

	// 下の筆から順に重ねる（後に描いたものが上）
	std::sort( brushes.begin(), brushes.end(), [] ( const Brush& a, const Brush& b ) { return a.order < b.order; } );

	for ( int variant = 0; variant < VARIANT_COUNT; ++variant )
	{
		for ( const Brush& brush : brushes )
		{
			// 形は style.hlsl の style_stroke_layer と同じ（長さの単位は筆の幅）
			const float redraw_x = unit( engine ) - 0.5f, redraw_y = unit( engine ) - 0.5f;
			const float jitter_x = brush.h1 - 0.5f + redraw_x * 0.06f;
			const float jitter_y = ( brush.h2 - 0.5f ) * 0.8f + redraw_y * 0.25f;
			const float center_x = ( brush.column + 0.5f + jitter_x ) * CELL_WIDTH;
			const float center_y = ( brush.row + 0.5f + jitter_y ) * CELL_HEIGHT;
			const float tilt = ( brush.h2 - 0.5f ) * 0.35f + redraw_x * 0.05f;
			const float cosine = std::cos( tilt ), sine = std::sin( tilt );
			const float half_length = CELL_WIDTH * ( 0.55f + 0.35f * brush.h1 );
			const float bend = ( brush.h1 - 0.5f ) * 0.9f;
			const float seed_x = brush.column * 3.7f + brush.h1 * 91.f, seed_y = brush.row * 3.7f + brush.h2 * 57.f;

			for ( int y = ( brush.row - 2 ) * CELL_HEIGHT; y < ( brush.row + 3 ) * CELL_HEIGHT; ++y )
			{
				for ( int x = ( brush.column - 1 ) * CELL_WIDTH; x < ( brush.column + 2 ) * CELL_WIDTH; ++x )
				{
					const float rx = x + 0.5f - center_x, ry = y + 0.5f - center_y;
					const float qx = ( rx * cosine + ry * sine ) / half_length;
					const float qy = ( ry * cosine - rx * sine ) / WIDTH_TEXELS + bend * ( qx * qx - 0.3f );

					if ( std::abs( qx ) > 1.3f || std::abs( qy ) > 1.1f )
					{
						continue;
					}

					const float pressure = 1.f - 0.55f * std::clamp( qx * 0.5f + 0.5f, 0.f, 1.f );
					const float bristle = value_noise( qx * 2.5f + seed_x, qy * 9.f + seed_y );
					const float body = 1.f - smooth( 0.5f, 0.85f, std::abs( qy ) / pressure + ( bristle - 0.5f ) * 0.5f );
					const float tips = 1.f - smooth( 0.6f, 1.f, std::abs( qx ) + ( bristle - 0.5f ) * 0.6f );
					const float alpha = body * tips;

					if ( alpha <= 0.25f )
					{
						continue;
					}

					const int dx = brush.column - floor_divide( x, CELL_WIDTH );
					const int dy = brush.row - floor_divide( y, CELL_HEIGHT );
					const std::size_t index = ( static_cast< std::size_t >( wrap( y, VARIANT_HEIGHT ) + variant * VARIANT_HEIGHT ) * WIDTH + wrap( x, WIDTH ) ) * 4;

					tile.pixels[ index + 0 ] = static_cast< std::uint8_t >( 1 + ( dy + 2 ) * 3 + ( dx + 1 ) );
					tile.pixels[ index + 1 ] = to_byte( std::min( alpha * 1.4f, 1.f ) * ( 0.82f + 0.18f * bristle ) );
					tile.pixels[ index + 2 ] = to_byte( jitter_x * 0.5f + 0.5f );
					tile.pixels[ index + 3 ] = to_byte( jitter_y * 0.5f + 0.5f );
				}
			}
		}
	}

	return tile;
}

} // namespace blue_sky::graphics::stroke
