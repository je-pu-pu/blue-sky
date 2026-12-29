#include "HumanTouch.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <sstream>
#include <string>

namespace blue_sky::graphics::stroke
{

HumanTouchModel HumanTouchModel::load( std::istream& in )
{
	HumanTouchModel model;
	Color color = { 164, 188, 151 };
	std::string line;

	while ( std::getline( in, line ) )
	{
		std::istringstream ss( line );
		std::string command;
		ss >> command;

		if ( command == "v" )
		{
			float x = 0.f, y = 0.f, z = 0.f;
			ss >> x >> y >> z;
			model.vertices.push_back( { x, -z, y } );
		}
		else if ( command == "c" )
		{
			int r = 0, g = 0, b = 0;

			if ( ss >> r >> g >> b )
			{
				color = { static_cast< std::uint8_t >( r ), static_cast< std::uint8_t >( g ), static_cast< std::uint8_t >( b ) };
			}
		}
		else if ( command == "f" )
		{
			std::vector< int > ids;
			bool is_valid = true;

			for ( int id; ss >> id; )
			{
				ids.push_back( id - 1 );
				is_valid = is_valid && id >= 1 && id <= static_cast< int >( model.vertices.size() );
			}

			if ( ! is_valid )
			{
				continue;
			}

			if ( ids.size() == 2 )
			{
				model.lines.push_back( { ids[ 0 ], ids[ 1 ] } );
			}
			else if ( ids.size() >= 4 )		// 3 角形は当時も描かなかった
			{
				model.faces.push_back( { { ids[ 0 ], ids[ 1 ], ids[ 2 ], ids[ 3 ] }, color } );
			}
		}
	}

	return model;
}

void HumanTouchCanvas::set_size( float width, float height )
{
	width_ = width;
	height_ = height;
	depth_width_ = std::max( 1, static_cast< int >( width ) / DEPTH_CELL_SIZE );
	depth_height_ = std::max( 1, static_cast< int >( height ) / DEPTH_CELL_SIZE );
}

int HumanTouchCanvas::random_step()
{
	return static_cast< int >( std::floor( ( random( 1.f ) + 1.f ) * 1.4999f ) ) - 1;
}

void HumanTouchCanvas::draw( const HumanTouchModel& model, const HumanTouchOptions& options )
{
	if ( depth_width_ == 0 )
	{
		set_size( width_, height_ );
	}

	segments_.clear();
	statistics_ = { };
	depth_.assign( static_cast< std::size_t >( depth_width_ ) * depth_height_, { 9999.f, -1 } );

	if ( positions_.size() != model.vertices.size() )
	{
		positions_.assign( model.vertices.size(), { 0.f, 0.f, 0.f } );		// 当時と同じく、左上の隅から飛んでくる
	}

	// 画面の座標へ変える（遠近は、奥行きの割合の 4 乗）。頂点は、目標との差の一部だけ進み、揺れる
	for ( std::size_t n = 0; n < model.vertices.size(); ++n )
	{
		Float3 v = model.vertices[ n ];

		for ( int i = 0; i < 3; ++i )
		{
			v[ i ] = v[ i ] * 0.25f - options.eye[ i ];
		}

		const float s = std::clamp( ( options.eye_far - v[ 2 ] ) / options.eye_far, 0.f, 2.f );
		const float scale = s * s * s * s * height_ * 0.5f;
		const Float3 target = { v[ 0 ] * scale + width_ * 0.5f, v[ 1 ] * scale + height_ * 0.5f, ( v[ 2 ] + options.eye_far ) * 0.0001f };

		Float3& p = positions_[ n ];
		p[ 0 ] += ( target[ 0 ] - p[ 0 ] ) * options.vertex_follow + random( options.vertex_shake ) * 0.5f;
		p[ 1 ] += ( target[ 1 ] - p[ 1 ] ) * options.vertex_follow + random( options.vertex_shake ) * 0.5f;
		p[ 2 ] += ( target[ 2 ] - p[ 2 ] ) * options.vertex_follow;
	}

	// 面は奥から、線は手前から描く
	if ( options.is_face_visible )
	{
		std::vector< float > keys( model.faces.size(), 0.f );
		std::vector< int > order( model.faces.size() );
		std::iota( order.begin(), order.end(), 0 );

		for ( std::size_t n = 0; n < keys.size(); ++n )
		{
			for ( const int id : model.faces[ n ].vertex ) { keys[ n ] += positions_[ id ][ 2 ]; }
		}

		std::sort( order.begin(), order.end(), [&] ( int a, int b ) { return keys[ a ] > keys[ b ]; } );

		for ( std::size_t n = 0; n < order.size(); ++n )
		{
			draw_face( model.faces[ order[ n ] ], static_cast< int >( n ), options );
		}
	}

	if ( options.is_line_visible )
	{
		std::vector< float > keys( model.lines.size() );
		std::vector< int > order( model.lines.size() );
		std::iota( order.begin(), order.end(), 0 );

		for ( std::size_t n = 0; n < keys.size(); ++n )
		{
			keys[ n ] = positions_[ model.lines[ n ].from ][ 2 ] + positions_[ model.lines[ n ].to ][ 2 ];
		}

		std::sort( order.begin(), order.end(), [&] ( int a, int b ) { return keys[ a ] < keys[ b ]; } );

		for ( const int n : order )
		{
			// 前後の判定の印は、当時の頂点の番号（1 つおき）。同じ頂点から出る線どうしは隠し合わない
			const auto& line = model.lines[ n ];
			draw_line( positions_[ line.from ], positions_[ line.to ], line.from * 2 + 1, options.line_width, options.line_width_plus, { 255, 255, 255 }, options );
		}
	}
}

/**
 * 面を、向かい合う 2 辺の間を渡る筆で塗りつぶす
 */
void HumanTouchCanvas::draw_face( const HumanTouchModel::Face& face, int id, const HumanTouchOptions& options )
{
	Float3 from = positions_[ face.vertex[ 0 ] ];
	Float3 to = positions_[ face.vertex[ 1 ] ];
	const Float3& to_end = positions_[ face.vertex[ 2 ] ];
	const Float3& from_end = positions_[ face.vertex[ 3 ] ];

	const float count = std::hypot( from_end[ 0 ] - from[ 0 ], from_end[ 1 ] - from[ 1 ] ) / ( std::max( options.face_width, 1.f ) * 1.2f );

	if ( count <= 1.f )
	{
		return;
	}

	const float from_step[ 2 ] = { ( from_end[ 0 ] - from[ 0 ] ) / count, ( from_end[ 1 ] - from[ 1 ] ) / count };
	const float to_step[ 2 ] = { ( to_end[ 0 ] - to[ 0 ] ) / count, ( to_end[ 1 ] - to[ 1 ] ) / count };

	from[ 2 ] = to[ 2 ] = ( from[ 2 ] + to[ 2 ] + from_end[ 2 ] + to_end[ 2 ] ) * 0.25f + options.face_offset;

	HumanTouchModel::Color color = face.color;

	for ( int n = 0; n < count - 1.f; ++n )
	{
		draw_line( from, to, id, options.face_width, options.face_width_plus, color, options );

		for ( auto& c : color )
		{
			c = static_cast< std::uint8_t >( std::clamp( c + random_step(), 0, 255 ) );
		}

		for ( int i = 0; i < 2; ++i )
		{
			from[ i ] += from_step[ i ];
			to[ i ] += to_step[ i ];
		}
	}
}

// 筆の歩きは 1 コマに何十万歩もあるので、Debug ビルドでもここだけは最適化する
#if defined( _MSC_VER ) && defined( _DEBUG )
#pragma runtime_checks( "", off )
#pragma optimize( "gt", on )
#endif

float HumanTouchCanvas::random( float range )
{
	random_state_ ^= random_state_ << 13;
	random_state_ ^= random_state_ >> 17;
	random_state_ ^= random_state_ << 5;

	return ( static_cast< float >( random_state_ >> 8 ) / 8388607.5f - 1.f ) * range;
}

bool HumanTouchCanvas::test_depth( int cell_x, int cell_y, float z, int id )
{
	if ( cell_x < 0 || cell_y < 0 || cell_x >= depth_width_ || cell_y >= depth_height_ )
	{
		return true;
	}

	DepthCell& cell = depth_.data()[ cell_y * depth_width_ + cell_x ];

	if ( cell.id == id )
	{
		cell.z = cell.z < z ? cell.z : z;
		return true;
	}

	if ( z < cell.z )
	{
		cell.z = z;
		cell.id = id;
		return true;
	}

	return false;
}

/**
 * 筆を from から to へ歩かせ、塗った区間を足す
 */
void HumanTouchCanvas::draw_line( const Float3& from, const Float3& to, int id, float width, float width_plus, const HumanTouchModel::Color& color, const HumanTouchOptions& options )
{
	const float from_x = from[ 0 ], from_y = from[ 1 ], to_x = to[ 0 ], to_y = to[ 1 ];

	if ( ( from_x < 0.f && to_x < 0.f ) || ( from_x > width_ && to_x > width_ ) || ( from_y < 0.f && to_y < 0.f ) || ( from_y > height_ && to_y > height_ ) )
	{
		return;
	}

	static constexpr float EDGE_RANDOM = 0.2f;
	static constexpr float MAX_TURN = 0.06f;	// 1 つの帯の中で曲がってよい角度（これより大きいと、太い筆の縁が角ばって見える）

	const float width_min = options.width_min, width_max = options.width_max;
	const float fix_plus = options.direction_fix_plus;
	const int max_step = options.max_step;
	const bool is_circle = options.is_circle;

	float x = from_x + random( EDGE_RANDOM );
	float y = from_y + random( EDGE_RANDOM );
	const float target_x = to_x + random( EDGE_RANDOM );
	const float target_y = to_y + random( EDGE_RANDOM );
	const float z = ( from[ 2 ] + to[ 2 ] ) * 0.5f;

	const float start_direction = std::atan2( target_y - y, target_x - x ) + options.direction_offset;
	const float drift = random( options.direction_offset ) * 0.1f;

	// 向きは角度でなく単位ベクトルで持つ（1 歩ごとの atan2・sin・cos を無くす）
	float dx = std::cos( start_direction );
	float dy = std::sin( start_direction );
	float fix = options.direction_fix;

	int cell_x = -10000, cell_y = -10000;
	bool is_visible = false;

	HumanTouchSegment segment;
	segment.color[ 0 ] = color[ 0 ];
	segment.color[ 1 ] = color[ 1 ];
	segment.color[ 2 ] = color[ 2 ];
	segment.color[ 3 ] = 255;

	bool is_open = false;		// 塗っている途中の区間があるか
	bool was_clamped = false;	// 1 歩前の太さが、上限か下限に着いていたか
	float turned = 0.f;			// 区間の中で曲がった角度
	int length = 0;				// 区間の歩数

	std::size_t circles = 0;
	int step = 0;

	for ( ; step < max_step; ++step )
	{
		const int cx = static_cast< int >( x ) / DEPTH_CELL_SIZE;
		const int cy = static_cast< int >( y ) / DEPTH_CELL_SIZE;

		// 1 本の筆の奥行きと印は同じなので、ます目が変わったときだけ調べればよい
		if ( cx != cell_x || cy != cell_y )
		{
			cell_x = cx;
			cell_y = cy;
			is_visible = test_depth( cx, cy, z, id );
		}

		const bool is_clamped = width >= width_max || width <= width_min;

		if ( is_visible )
		{
			++circles;

			if ( ! is_open )
			{
				segment.from[ 0 ] = segment.to[ 0 ] = x;
				segment.from[ 1 ] = segment.to[ 1 ] = y;
				segment.width[ 0 ] = segment.width[ 1 ] = width;
				is_open = true;
				turned = 0.f;
				length = 0;
			}
			else
			{
				segment.to[ 0 ] = x;
				segment.to[ 1 ] = y;
				segment.width[ 1 ] = width;
				++length;

				// 帯がまっすぐで、太り方も一定とみなせなくなったら、ここで区切って続きを始める
				if ( turned > MAX_TURN || turned < -MAX_TURN || is_clamped != was_clamped || is_circle )
				{
					if ( is_circle )
					{
						segment.to[ 0 ] = segment.from[ 0 ];
						segment.to[ 1 ] = segment.from[ 1 ];
						segment.width[ 1 ] = segment.width[ 0 ];
					}

					segments_.push_back( segment );
					segment.from[ 0 ] = x;
					segment.from[ 1 ] = y;
					segment.width[ 0 ] = width;
					turned = 0.f;
					length = 0;
				}
			}
		}
		else
		{
			if ( is_open )
			{
				segments_.push_back( segment );
				is_open = false;
			}

			width *= 0.9f;	// 隠れている間は筆が浮く
		}

		was_clamped = is_clamped;

		x += dx;
		y += dy;
		width += width_plus;
		width = width > width_max ? width_max : width;
		width = width < width_min ? width_min : width;

		const float rx = target_x - x;
		const float ry = target_y - y;

		if ( rx * rx + ry * ry < 1.f )
		{
			// 終点に着いた
			if ( is_open )
			{
				segment.to[ 0 ] = target_x;
				segment.to[ 1 ] = target_y;
				segment.width[ 1 ] = width;
				++circles;
			}

			break;
		}

		// 終点の方へ、向きを少しだけ直す
		const float cross = dx * ry - dy * rx;
		const float dot = dx * rx + dy * ry;
		const float turn = ( cross > 0.f || ( cross == 0.f && dot < 0.f ) ? fix : ( cross < 0.f ? -fix : 0.f ) ) + drift;

		fix += fix_plus;
		turned += turn;

		float s = turn, c = 1.f - turn * turn * 0.5f;

		if ( turn > 0.05f || turn < -0.05f )
		{
			s = std::sin( turn );
			c = std::cos( turn );
		}

		const float nx = dx * c - dy * s;
		const float ny = dx * s + dy * c;
		const float normalize = ( 3.f - ( nx * nx + ny * ny ) ) * 0.5f;

		dx = nx * normalize;
		dy = ny * normalize;
	}

	if ( is_open )
	{
		segments_.push_back( segment );
	}

	++statistics_.strokes;
	statistics_.steps += step;
	statistics_.circles += circles;
}

#if defined( _MSC_VER ) && defined( _DEBUG )
#pragma optimize( "", on )
#pragma runtime_checks( "", restore )
#endif

} // namespace blue_sky::graphics::stroke
