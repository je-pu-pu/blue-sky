#include "StrokeBuilder.h"

#include <DirectXPackedVector.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <random>
#include <tuple>
#include <utility>

namespace blue_sky::graphics::stroke
{

namespace
{

using Float3 = SurfaceTriangle::Float3;

Float3 operator + ( const Float3& a, const Float3& b ) { return { a[ 0 ] + b[ 0 ], a[ 1 ] + b[ 1 ], a[ 2 ] + b[ 2 ] }; }
Float3 operator - ( const Float3& a, const Float3& b ) { return { a[ 0 ] - b[ 0 ], a[ 1 ] - b[ 1 ], a[ 2 ] - b[ 2 ] }; }
Float3 operator * ( const Float3& a, float s ) { return { a[ 0 ] * s, a[ 1 ] * s, a[ 2 ] * s }; }

float dot( const Float3& a, const Float3& b ) { return a[ 0 ] * b[ 0 ] + a[ 1 ] * b[ 1 ] + a[ 2 ] * b[ 2 ]; }
Float3 cross( const Float3& a, const Float3& b ) { return { a[ 1 ] * b[ 2 ] - a[ 2 ] * b[ 1 ], a[ 2 ] * b[ 0 ] - a[ 0 ] * b[ 2 ], a[ 0 ] * b[ 1 ] - a[ 1 ] * b[ 0 ] }; }
float length( const Float3& a ) { return std::sqrt( dot( a, a ) ); }

Float3 normalize( const Float3& a )
{
	const float l = length( a );
	return l > 1e-12f ? a * ( 1.f / l ) : Float3 { 0.f, 1.f, 0.f };
}

/// 位置の近い頂点を 1 つとみなすための番号（1 ミリの目）
using PositionKey = std::tuple< long long, long long, long long >;

PositionKey get_position_key( const Float3& p )
{
	return { std::llround( p[ 0 ] * 1000.0 ), std::llround( p[ 1 ] * 1000.0 ), std::llround( p[ 2 ] * 1000.0 ) };
}

struct Triangle
{
	Float3 p[ 3 ];
	int vertex[ 3 ];
	Float3 normal;
	float area;
	int face = -1;
};

/// つながった同じ向きの三角形のまとまり
struct Face
{
	Float3 normal { 0.f, 1.f, 0.f };
	float angle = 0.f;								///< 筆の向き（get_tangent の軸からの角度）
	bool is_planar = true;							///< 平らな面か（丸い物の面なら false）
	std::vector< std::pair< Float3, Float3 > > edges;	///< 面の端の辺
};

int find_root( std::vector< int >& parent, int n )
{
	while ( parent[ n ] != n )
	{
		parent[ n ] = parent[ parent[ n ] ];
		n = parent[ n ];
	}

	return n;
}

Stroke make_stroke( const Float3& center, const Float3& normal, const Float3& direction, float half_length, float half_width, float seed, Kind kind )
{
	using DirectX::PackedVector::XMConvertFloatToHalf;

	const auto pack = [] ( float v ) { return static_cast< std::int8_t >( std::lround( std::clamp( v, -1.f, 1.f ) * 127.f ) ); };

	Stroke s;

	for ( int n = 0; n < 3; ++n )
	{
		s.position[ n ] = center[ n ];
		s.normal[ n ] = pack( normal[ n ] );
		s.direction[ n ] = pack( direction[ n ] );
	}

	s.normal[ 3 ] = s.direction[ 3 ] = 0;

	s.params[ 0 ] = XMConvertFloatToHalf( half_length );
	s.params[ 1 ] = XMConvertFloatToHalf( half_width );
	s.params[ 2 ] = XMConvertFloatToHalf( seed );
	s.params[ 3 ] = XMConvertFloatToHalf( static_cast< float >( kind ) );

	return s;
}

/// 筆の太さの段（Stroke::normal の 4 つ目）
std::int8_t pack_width( float width )
{
	return static_cast< std::int8_t >( std::lround( std::clamp( std::log2( width ) * 12.f, -127.f, 127.f ) ) );
}

/// 面の上の座標の軸（横向き。上や下を向いた面なら X）
Float3 get_tangent( const Float3& normal )
{
	return std::abs( normal[ 1 ] ) > 0.9f ? normalize( Float3 { 1.f, 0.f, 0.f } - normal * normal[ 0 ] ) : normalize( cross( { 0.f, 1.f, 0.f }, normal ) );
}

/**
 * 面の筆の向きを、面の形から決める
 *
 * 広い壁は横向きの辺に沿わせ、柱のように細い面は縦に塗る。床や屋根は長い辺に沿わせる。丸い物は横に巻きつける（細長ければ縦）
 */
float choose_angle( const Face& face )
{
	static constexpr int BIN_COUNT = 18;
	static constexpr float PI = 3.14159265f;

	const Float3 u = get_tangent( face.normal );
	const Float3 v = cross( face.normal, u );
	const bool is_wall = std::abs( face.normal[ 1 ] ) <= 0.7f;

	float lower[ 2 ] = { 1e30f, 1e30f }, upper[ 2 ] = { -1e30f, -1e30f };
	float weights[ BIN_COUNT ] = { };

	for ( const auto& [ a, b ] : face.edges )
	{
		const Float3 d = b - a;
		const float x = dot( d, u ), y = dot( d, v );
		const int bin = static_cast< int >( std::floor( std::atan2( y, x ) / PI * BIN_COUNT + 0.5f ) + BIN_COUNT * 2 ) % BIN_COUNT;

		weights[ bin ] += std::sqrt( x * x + y * y );

		for ( const auto& p : { a, b } )
		{
			lower[ 0 ] = std::min( lower[ 0 ], dot( p, u ) ); upper[ 0 ] = std::max( upper[ 0 ], dot( p, u ) );
			lower[ 1 ] = std::min( lower[ 1 ], dot( p, v ) ); upper[ 1 ] = std::max( upper[ 1 ], dot( p, v ) );
		}
	}

	const float width = upper[ 0 ] - lower[ 0 ], height = upper[ 1 ] - lower[ 1 ];

	if ( is_wall && width < 1.2f && height > width * 3.f )
	{
		return PI * 0.5f;
	}

	if ( ! face.is_planar )
	{
		return 0.f;
	}

	// いちばん長い辺の向き（壁なら、横から 45 度までの辺だけで比べる）
	int best = 0;

	for ( int n = 0; n < BIN_COUNT; ++n )
	{
		const bool is_horizontal = n <= BIN_COUNT / 4 || n >= BIN_COUNT - BIN_COUNT / 4;

		if ( ( ! is_wall || is_horizontal ) && weights[ n ] > weights[ best ] )
		{
			best = n;
		}
	}

	return best * PI / BIN_COUNT;
}

/**
 * 近くの面の端の向きを求める
 *
 * @return range より近くに端が無ければ false
 */
bool find_near_edge( const Face& face, const Float3& p, float range, Float3& direction )
{
	float nearest = range * range;
	bool is_found = false;

	for ( const auto& [ a, b ] : face.edges )
	{
		const Float3 d = b - a;
		const float t = std::clamp( dot( p - a, d ) / std::max( dot( d, d ), 1e-9f ), 0.f, 1.f );
		const Float3 r = p - ( a + d * t );

		if ( dot( r, r ) < nearest )
		{
			nearest = dot( r, r );
			direction = normalize( d );
			is_found = true;
		}
	}

	return is_found;
}

/**
 * 中心から前後（x）と左右（y）に、面の端までの距離を求める
 *
 * @param reach 前・後ろ・左・右の距離（呼ぶ側が上限を入れておく。端が近ければ縮める）
 */
void limit_by_edges( const Face& face, const Float3& center, const Float3& direction, const Float3& side, float ( & reach )[ 4 ] )
{
	for ( const auto& [ a, b ] : face.edges )
	{
		const Float3 ra = a - center, rb = b - center;
		const float ax = dot( ra, direction ), ay = dot( ra, side );
		const float bx = dot( rb, direction ), by = dot( rb, side );

		if ( ( ay > 0.f ) != ( by > 0.f ) )
		{
			const float x = ax + ( bx - ax ) * ( ay / ( ay - by ) );
			float& r = reach[ x > 0.f ? 0 : 1 ];
			r = std::min( r, std::abs( x ) );
		}

		if ( ( ax > 0.f ) != ( bx > 0.f ) )
		{
			const float y = ay + ( by - ay ) * ( ax / ( ax - bx ) );
			float& r = reach[ y > 0.f ? 2 : 3 ];
			r = std::min( r, std::abs( y ) );
		}
	}
}

/// 0〜1 の乱数（種を決めておき、同じ形からはいつも同じ筆を作る）
class Random
{
public:
	explicit Random( unsigned int seed ) : engine_( seed ) { }

	float operator () () { return unit_( engine_ ); }

private:
	std::mt19937 engine_;
	std::uniform_real_distribution< float > unit_ { 0.f, 1.f };
};

/// 筆を置く表面 : 頂点をまとめた三角形と、つながった同じ向きの面
struct Surface
{
	std::vector< Triangle > triangles;
	std::vector< Face > faces;
	std::map< std::pair< int, int >, std::vector< int > > edge_map;		///< 辺（両端の頂点の番号）→ それを使う三角形
	float total_area = 0.f;
	float extent = 0.f;		///< 全体の大きさ（囲む箱の対角線）
};

/// 太さの段
struct Levels
{
	float finest;			///< いちばん細い段の幅
	int count;				///< 段の数（1 段ごとに幅が 2 倍）
	float stroke_area;		///< 幅 1 の筆 1 本が受け持つ広さ
};

/// 頂点をまとめ、つぶれた三角形を除く
Surface merge_vertices( const std::vector< SurfaceTriangle >& source )
{
	Surface surface;
	std::map< PositionKey, int > vertex_map;
	Float3 lower { 1e30f, 1e30f, 1e30f }, upper { -1e30f, -1e30f, -1e30f };

	for ( const auto& s : source )
	{
		Triangle t;

		for ( int n = 0; n < 3; ++n )
		{
			t.p[ n ] = s.position[ n ];
			t.vertex[ n ] = vertex_map.try_emplace( get_position_key( t.p[ n ] ), static_cast< int >( vertex_map.size() ) ).first->second;
		}

		const Float3 c = cross( t.p[ 1 ] - t.p[ 0 ], t.p[ 2 ] - t.p[ 0 ] );
		t.area = length( c ) * 0.5f;

		if ( t.area < 1e-7f || t.vertex[ 0 ] == t.vertex[ 1 ] || t.vertex[ 1 ] == t.vertex[ 2 ] || t.vertex[ 2 ] == t.vertex[ 0 ] )
		{
			continue;
		}

		t.normal = normalize( c );

		if ( dot( t.normal, s.normal ) < 0.f )
		{
			t.normal = t.normal * -1.f;
		}

		for ( int n = 0; n < 3; ++n )
		{
			for ( int axis = 0; axis < 3; ++axis )
			{
				lower[ axis ] = std::min( lower[ axis ], t.p[ n ][ axis ] );
				upper[ axis ] = std::max( upper[ axis ], t.p[ n ][ axis ] );
			}
		}

		surface.total_area += t.area;
		surface.triangles.push_back( t );
	}

	surface.extent = length( upper - lower );

	return surface;
}

/// 辺を共有する、向きの近い三角形を 1 つの面にまとめる
void group_faces( Surface& surface )
{
	auto& triangles = surface.triangles;
	auto& faces = surface.faces;
	auto& edge_map = surface.edge_map;

	for ( int i = 0; i < static_cast< int >( triangles.size() ); ++i )
	{
		for ( int n = 0; n < 3; ++n )
		{
			const int a = triangles[ i ].vertex[ n ], b = triangles[ i ].vertex[ ( n + 1 ) % 3 ];
			edge_map[ std::minmax( a, b ) ].push_back( i );
		}
	}

	std::vector< int > parent( triangles.size() );
	std::iota( parent.begin(), parent.end(), 0 );

	for ( const auto& [ key, users ] : edge_map )
	{
		for ( size_t n = 1; n < users.size(); ++n )
		{
			if ( dot( triangles[ users[ 0 ] ].normal, triangles[ users[ n ] ].normal ) > 0.97f )
			{
				parent[ find_root( parent, users[ n ] ) ] = find_root( parent, users[ 0 ] );
			}
		}
	}

	std::map< int, int > face_map;

	for ( int i = 0; i < static_cast< int >( triangles.size() ); ++i )
	{
		const auto [ f, is_new ] = face_map.try_emplace( find_root( parent, i ), static_cast< int >( faces.size() ) );
		triangles[ i ].face = f->second;

		if ( is_new )
		{
			Face face;
			face.normal = triangles[ i ].normal;
			faces.push_back( face );
		}

		Face& face = faces[ f->second ];
		face.is_planar = face.is_planar && dot( face.normal, triangles[ i ].normal ) > 0.97f;
	}
}

/// 辺の両端の位置
std::pair< Float3, Float3 > get_edge_ends( const Triangle& triangle, const std::pair< int, int >& key )
{
	Float3 a { }, b { };

	for ( int n = 0; n < 3; ++n )
	{
		if ( triangle.vertex[ n ] == key.first ) { a = triangle.p[ n ]; }
		if ( triangle.vertex[ n ] == key.second ) { b = triangle.p[ n ]; }
	}

	return { a, b };
}

/// 面の端の辺か（その面の中では、1 つの三角形だけが使う）
bool is_face_edge( const Surface& surface, const std::vector< int >& users, int face )
{
	return std::count_if( users.begin(), users.end(), [&] ( int j ) { return surface.triangles[ j ].face == face; } ) == 1;
}

/// 面の端の辺を集め、面ごとに筆の向きを決める
void set_up_faces( Surface& surface )
{
	for ( const auto& [ key, users ] : surface.edge_map )
	{
		const auto ends = get_edge_ends( surface.triangles[ users[ 0 ] ], key );

		for ( const int i : users )
		{
			const int face = surface.triangles[ i ].face;

			if ( is_face_edge( surface, users, face ) )
			{
				surface.faces[ face ].edges.push_back( ends );
			}
		}
	}

	for ( auto& face : surface.faces )
	{
		face.angle = choose_angle( face );
	}
}

/// 輪郭の線 : 面の端と、折れ目に引く
void add_outlines( std::vector< Stroke >& strokes, const Surface& surface, const StrokeOptions& options, Random& random )
{
	for ( const auto& [ key, users ] : surface.edge_map )
	{
		const auto [ a, b ] = get_edge_ends( surface.triangles[ users[ 0 ] ], key );

		Float3 normal { 0.f, 0.f, 0.f };
		bool is_crease = users.size() == 1;

		for ( const int i : users )
		{
			normal = normal + surface.triangles[ i ].normal;
			is_crease = is_crease || dot( surface.triangles[ i ].normal, surface.triangles[ users[ 0 ] ].normal ) < 0.8f;
		}

		const float edge_length = length( b - a );

		if ( ! is_crease || edge_length < 0.01f )
		{
			continue;
		}

		// 長い辺は、手で引ける長さに分けて継ぎ足す。端は少し行き過ぎる
		const int count = std::max( 1, static_cast< int >( std::ceil( edge_length / options.line_segment ) ) );
		const float half = edge_length / count * 0.5f;
		const Float3 direction = normalize( b - a );
		const Float3 line_normal = length( normal ) > 0.01f ? normalize( normal ) : surface.triangles[ users[ 0 ] ].normal;

		for ( int n = 0; n < count; ++n )
		{
			const Float3 center = a + direction * ( half * ( 2 * n + 1 ) );
			strokes.push_back( make_stroke( center, line_normal, direction, half * 1.06f + std::min( 0.03f, half * 0.1f ), 0.01f, random(), KIND_LINE ) );

			// 引き直した 2 本目（ところどころ）
			if ( random() < 0.55f )
			{
				strokes.push_back( make_stroke( center + direction * ( ( random() - 0.5f ) * half * 0.3f ), line_normal, direction, half * ( 0.7f + 0.4f * random() ), 0.007f, random(), KIND_LINE ) );
			}
		}
	}
}

/// 太さの段を決める : 小さな物は細い筆から、広い物は数が上限に収まる太さから
Levels choose_levels( const Surface& surface, const StrokeOptions& options )
{
	const float stroke_area = options.aspect * 0.7f / options.coverage;

	float finest = std::min( options.finest_width, surface.extent * 0.06f );
	finest = std::max( finest, std::sqrt( surface.total_area * 1.84f / ( stroke_area * static_cast< float >( std::max< std::size_t >( options.max_stroke_count, 1 ) ) ) ) );

	const float coarsest = std::max( finest, std::min( options.coarsest_width, surface.extent * 0.2f ) );

	return { finest, 1 + static_cast< int >( std::floor( std::log2( coarsest / finest ) + 0.001f ) ), stroke_area };
}

/// 塗りの筆 : 太い段から順に、面を敷き詰める
void add_fills( std::vector< Stroke >& strokes, const Surface& surface, const Levels& levels, const StrokeOptions& options, Random& random )
{
	for ( int level = levels.count - 1; level >= 0; --level )
	{
		const float width = levels.finest * std::exp2( static_cast< float >( level ) );
		const Kind kind = static_cast< Kind >( ( level == 0 ? KIND_FILL_FINEST : 0 ) | ( level == levels.count - 1 ? KIND_FILL_COARSEST : 0 ) );
		float carry = random();	// 端数は次の三角形へ送る（小さな三角形が並ぶ所でも、全体の数が合うように）

		for ( const auto& t : surface.triangles )
		{
			const Face& face = surface.faces[ t.face ];
			carry += t.area / ( levels.stroke_area * width * width ) * ( level == 0 ? 1.5f : 1.f );

			const Float3 u = get_tangent( t.normal );
			const Float3 v = cross( t.normal, u );

			for ( ; carry >= 1.f; carry -= 1.f )
			{
				float r1 = random(), r2 = random();
				if ( r1 + r2 > 1.f ) { r1 = 1.f - r1; r2 = 1.f - r2; }

				Float3 center = t.p[ 0 ] + ( t.p[ 1 ] - t.p[ 0 ] ) * r1 + ( t.p[ 2 ] - t.p[ 0 ] ) * r2;

				// 面の向きに沿わせ、たまに斜めに置く（そろいすぎると機械で引いたように見える）
				const float angle = face.angle + ( random() - 0.5f ) * ( random() < 0.08f ? 1.2f : 0.5f );
				Float3 direction = u * std::cos( angle ) + v * std::sin( angle );

				// 面の端の近くは、端に沿って縁取る
				Float3 edge;

				if ( find_near_edge( face, center, width * 1.2f, edge ) && random() < 0.75f )
				{
					const float tilt = ( random() - 0.5f ) * 0.2f;
					direction = edge * std::cos( tilt ) + cross( t.normal, edge ) * std::sin( tilt );
				}

				direction = normalize( direction - t.normal * dot( direction, t.normal ) );
				const Float3 side = cross( t.normal, direction );

				const float half_length = width * options.aspect * 0.5f * ( 0.7f + 0.6f * random() );
				const float half_width = width * 0.5f * ( 0.8f + 0.4f * random() );
				const float overhang = std::min( width, 0.12f ) * options.overhang * random();

				float reach[ 4 ] = { half_length, half_length, half_width, half_width };
				limit_by_edges( face, center, direction, side, reach );

				for ( int n = 0; n < 4; ++n )
				{
					reach[ n ] = std::min( n < 2 ? half_length : half_width, reach[ n ] + overhang );
				}

				center = center + direction * ( ( reach[ 0 ] - reach[ 1 ] ) * 0.5f ) + side * ( ( reach[ 2 ] - reach[ 3 ] ) * 0.5f );

				strokes.push_back( make_stroke( center, t.normal, direction, ( reach[ 0 ] + reach[ 1 ] ) * 0.5f, ( reach[ 2 ] + reach[ 3 ] ) * 0.5f, random(), kind ) );
				strokes.back().normal[ 3 ] = pack_width( width );
			}
		}
	}
}

/// 走りすぎる筆 : 塗りの筆より長く、面の端まで来たらそこを終点にする（そこから先へ走りすぎるのは stroke.hlsl の gs_stroke_line）
void add_runs( std::vector< Stroke >& strokes, const Surface& surface, const Levels& levels, const StrokeOptions& options, Random& random )
{
	for ( int level = levels.count - 1; level >= 0; --level )
	{
		const float width = levels.finest * std::exp2( static_cast< float >( level ) );
		const Kind kind = static_cast< Kind >( KIND_RUN | ( level == 0 ? KIND_FILL_FINEST : 0 ) | ( level == levels.count - 1 ? KIND_FILL_COARSEST : 0 ) );

		const auto add_run = [&] ( const Face& face, const Float3& normal, const Float3& center, const Float3& direction )
		{
			const float half_length = width * options.aspect * ( 1.f + random() );
			float reach[ 4 ] = { half_length, half_length, width, width };
			limit_by_edges( face, center, direction, cross( normal, direction ), reach );

			if ( reach[ 0 ] + reach[ 1 ] < width * 2.f )
			{
				return;		// 面が狭くて、筆を走らせられない
			}

			strokes.push_back( make_stroke( center + direction * ( ( reach[ 0 ] - reach[ 1 ] ) * 0.5f ), normal, direction, ( reach[ 0 ] + reach[ 1 ] ) * 0.5f, width * 0.5f, random(), kind ) );
			strokes.back().normal[ 3 ] = pack_width( width );
		};

		float carry = 0.f;

		for ( const auto& t : surface.triangles )
		{
			const Face& face = surface.faces[ t.face ];
			const Float3 u = get_tangent( t.normal );
			const Float3 v = cross( t.normal, u );

			carry += t.area / ( levels.stroke_area * width * width ) * options.run_density;

			for ( ; carry >= 1.f; carry -= 1.f )
			{
				float r1 = random(), r2 = random();
				if ( r1 + r2 > 1.f ) { r1 = 1.f - r1; r2 = 1.f - r2; }

				const float angle = face.angle + ( random() - 0.5f ) * 0.6f + ( random() < 0.5f ? 3.14159265f : 0.f );
				add_run( face, t.normal, t.p[ 0 ] + ( t.p[ 1 ] - t.p[ 0 ] ) * r1 + ( t.p[ 2 ] - t.p[ 0 ] ) * r2, u * std::cos( angle ) + v * std::sin( angle ) );
			}

			// 面の端 : 内側から外へ向かって渡す
			for ( int n = 0; n < 3; ++n )
			{
				const auto& users = surface.edge_map.at( std::minmax( t.vertex[ n ], t.vertex[ ( n + 1 ) % 3 ] ) );

				if ( ! is_face_edge( surface, users, t.face ) )
				{
					continue;
				}

				const Float3& a = t.p[ n ];
				const Float3 edge = t.p[ ( n + 1 ) % 3 ] - a;
				const float edge_length = length( edge );
				const Float3 along = normalize( edge );
				Float3 outward = cross( along, t.normal );

				if ( dot( outward, t.p[ ( n + 2 ) % 3 ] - a ) > 0.f )
				{
					outward = outward * -1.f;
				}

				// 面の筆の向きが端を横切るならその向き、端に沿うなら外へ向ける
				Float3 base = u * std::cos( face.angle ) + v * std::sin( face.angle );
				base = std::abs( dot( base, outward ) ) > 0.5f ? base * ( dot( base, outward ) > 0.f ? 1.f : -1.f ) : outward;

				for ( float x = random() * width * options.run_edge_interval; x < edge_length; x += width * options.run_edge_interval * ( 0.5f + random() ) )
				{
					const float tilt = ( random() - 0.5f ) * 0.7f;
					const Float3 direction = base * std::cos( tilt ) + cross( t.normal, base ) * std::sin( tilt );
					add_run( face, t.normal, a + along * x - outward * std::min( width * 0.5f, t.area / edge_length ), direction );
				}
			}
		}
	}
}

} // namespace

std::vector< Stroke > build_strokes( const std::vector< SurfaceTriangle >& source, const StrokeOptions& options )
{
	std::vector< Stroke > strokes;

	Surface surface = merge_vertices( source );

	if ( surface.triangles.empty() )
	{
		return strokes;
	}

	group_faces( surface );
	set_up_faces( surface );

	const Levels levels = choose_levels( surface, options );

	Random random( 20121224 );
	add_outlines( strokes, surface, options, random );
	add_fills( strokes, surface, levels, options, random );

	// 乱数を分けて、走りすぎる筆の数を変えても塗りの筆の置き方が変わらないようにする
	Random run_random( 20121225 );
	add_runs( strokes, surface, levels, options, run_random );

	return strokes;
}

std::vector< SurfaceTriangle > scale_surface( const std::vector< SurfaceTriangle >& triangles, const Float3& size )
{
	std::vector< SurfaceTriangle > scaled = triangles;

	for ( auto& t : scaled )
	{
		for ( int axis = 0; axis < 3; ++axis )
		{
			for ( auto& p : t.position ) { p[ axis ] *= size[ axis ]; }
			t.normal[ axis ] /= size[ axis ];
		}
	}

	return scaled;
}

float round_size( float size )
{
	return std::exp2( std::round( std::log2( size ) * 4.f ) / 4.f );
}

std::vector< StrokeCell > sort_into_cells( std::vector< Stroke >& strokes )
{
	using DirectX::PackedVector::XMConvertHalfToFloat;

	/// 種類・太さの段・場所（段ごとに決めた目の番号）
	using CellKey = std::tuple< int, int, int, int, int >;
	std::map< CellKey, std::vector< Stroke > > cells;

	for ( const auto& s : strokes )
	{
		const int kind = static_cast< int >( XMConvertHalfToFloat( s.params[ 3 ] ) + 0.5f );
		const float size = kind == KIND_LINE ? 8.f : std::max( 4.f, std::exp2( s.normal[ 3 ] / 12.f ) * 32.f );
		const auto index = [&] ( int axis ) { return static_cast< int >( std::floor( s.position[ axis ] / size ) ); };

		cells[ { kind, s.normal[ 3 ], index( 0 ), index( 1 ), index( 2 ) } ].push_back( s );
	}

	std::vector< StrokeCell > result;
	result.reserve( cells.size() );
	strokes.clear();

	for ( const auto& [ key, list ] : cells )
	{
		const int kind = std::get< 0 >( key );

		StrokeCell cell;
		cell.first = strokes.size();
		cell.count = list.size();
		cell.width = kind == KIND_LINE ? 0.f : std::exp2( std::get< 1 >( key ) / 12.f );
		cell.is_finest = kind != KIND_LINE && ( kind & KIND_FILL_FINEST ) != 0;
		cell.is_coarsest = kind != KIND_LINE && ( kind & KIND_FILL_COARSEST ) != 0;
		cell.is_run = kind >= KIND_RUN;

		Float3 lower { 1e30f, 1e30f, 1e30f }, upper { -1e30f, -1e30f, -1e30f };

		for ( const auto& s : list )
		{
			const float reach = XMConvertHalfToFloat( s.params[ 0 ] ) + XMConvertHalfToFloat( s.params[ 1 ] );

			for ( int axis = 0; axis < 3; ++axis )
			{
				lower[ axis ] = std::min( lower[ axis ], s.position[ axis ] - reach );
				upper[ axis ] = std::max( upper[ axis ], s.position[ axis ] + reach );
			}
		}

		const Float3 center = ( lower + upper ) * 0.5f;
		std::copy( center.begin(), center.end(), cell.center );
		cell.radius = length( upper - lower ) * 0.5f;

		strokes.insert( strokes.end(), list.begin(), list.end() );
		result.push_back( cell );
	}

	return result;
}

} // namespace blue_sky::graphics::stroke
