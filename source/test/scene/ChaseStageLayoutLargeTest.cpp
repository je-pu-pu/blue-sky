#include "pch.h"

#include <filesystem>
#include <blue_sky/chase/ChaseStageLayoutLarge.h>

#include <blue_sky/ecs/component/chase/RideComponent.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{

using namespace blue_sky::chase_stage;

/// 立てる面（地面と箱の上）を、歩く・低い段を上がる・無傷で飛び降りるだけでたどる。箱ごとに升目へ書き込むので、広いステージでも速い
class LargeWalk
{
public:
	static constexpr float cell = 0.25f;
	static constexpr int size = 432;                 ///< 108m 四方
	static constexpr float max_step = 0.25f;         ///< 階段の 1 段。跳ばずに上がれる高さ
	static constexpr float safe_drop = 3.25f;        ///< 無傷の落差

	struct Face { float y; bool is_open; float distance; };

	/// margin : 箱をこれだけ太らせて、頭上と横の空きを見る（体の半径）
	explicit LargeWalk( const Layout& l, const std::vector< Rect >& closed = {}, float margin = 0.f ) : columns_( size * size )
	{
		std::vector< std::vector< std::pair< float, float > > > solids( size * size );
		auto each = [&] ( const Rect& r, float grow, auto f )
		{
			for ( int z = std::max( 0, to_cell( r.min_z - grow ) ); z <= std::min( size - 1, to_cell( r.max_z + grow ) ); ++z )
			{
				for ( int x = std::max( 0, to_cell( r.min_x - grow ) ); x <= std::min( size - 1, to_cell( r.max_x + grow ) ); ++x )
				{
					if ( r.contains( to_world( x ), to_world( z ), grow ) ) { f( z * size + x ); }
				}
			}
		};
		for ( auto& c : columns_ ) { c.push_back( { 0.f, true, -1.f } ); }
		for ( const auto& b : l.blocks )
		{
			if ( ! b.is_solid ) { continue; }
			each( b.rect, 0.045f, [&] ( int i ) { columns_[ i ].push_back( { b.top, true, -1.f } ); } );
			each( b.rect, margin, [&] ( int i ) { solids[ i ].push_back( { b.bottom, b.top } ); } );
		}
		for ( int i = 0; i < size * size; ++i )
		{
			const float x = to_world( i % size ), z = to_world( i / size );
			for ( auto& f : columns_[ i ] )
			{
				for ( const auto& [ bottom, top ] : solids[ i ] ) { if ( top > f.y + ( margin > 0.f ? 0.45f : 0.01f ) && bottom < f.y + 1.6f ) { f.is_open = false; } }
				if ( std::abs( x ) > l.half + 0.6f || std::abs( z ) > l.half + 0.6f ) { f.is_open = false; }    // 門の外は回り込めない
			}
		}
		solids_ = std::move( solids );
		for ( const auto& r : closed ) { each( r, 0.f, [&] ( int i ) { for ( auto& f : columns_[ i ] ) { if ( f.y < 2.5f ) { f.is_open = false; } } } ); }
	}

	void walk_from( float x, float y, float z, bool can_drop = true )
	{
		for ( auto& c : columns_ ) { for ( auto& f : c ) { f.distance = -1.f; } }
		std::vector< std::pair< int, int > > queue;
		const int start = index( x, z );
		for ( std::size_t k = 0; k < columns_[ start ].size(); ++k )
		{
			auto& f = columns_[ start ][ k ];
			if ( f.is_open && std::abs( f.y - y ) < 0.25f ) { f.distance = 0.f; queue.push_back( { start, static_cast< int >( k ) } ); }
		}
		for ( std::size_t head = 0; head < queue.size(); ++head )
		{
			const auto [ i, k ] = queue[ head ];
			const Face from = columns_[ i ][ k ];
			for ( const auto& [ dx, dz ] : { std::pair{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } } )
			{
				const int nx = i % size + dx, nz = i / size + dz;
				if ( nx < 0 || nz < 0 || nx >= size || nz >= size ) { continue; }
				const int n = nz * size + nx;
				for ( std::size_t m = 0; m < columns_[ n ].size(); ++m )
				{
					auto& to = columns_[ n ][ m ];
					if ( ! to.is_open || to.distance >= 0.f || to.y > from.y + max_step || to.y < from.y - ( can_drop ? safe_drop : max_step ) ) { continue; }
					// 壁や床を突き抜けて下りない
					if ( std::any_of( solids_[ n ].begin(), solids_[ n ].end(), [&] ( const auto& s ) { return s.second > to.y + 0.3f && s.first < from.y + 1.6f; } ) && to.y < from.y - 0.3f ) { continue; }
					to.distance = from.distance + cell;
					queue.push_back( { n, static_cast< int >( m ) } );
				}
			}
		}
	}

	/// 歩いた道のり。着けない所は負
	float distance( float x, float y, float z ) const
	{
		for ( const auto& f : columns_[ index( x, z ) ] ) { if ( std::abs( f.y - y ) < 0.25f && f.is_open && f.distance >= 0.f ) { return f.distance; } }
		return -1.f;
	}

	/// 向きを変えない門番の見ている所を、通れなくする。さえぎる物の陰と、足元の高さの違う所は含めない。range : しゃがんでも気づかれる距離
	void close_seen( const EnemyPlan& guard, float range )
	{
		const auto& post = guard.posts.front();
		const auto& p = post.position;
		for ( int i = 0; i < size * size; ++i )
		{
			const float x = to_world( i % size ), z = to_world( i / size ), dx = x - p.x, dz = z - p.z, d = std::hypot( dx, dz );
			if ( d > range || d < 0.1f || ( dx * std::sin( post.yaw ) + dz * std::cos( post.yaw ) ) / d < std::cos( guard.view_half_angle ) ) { continue; }
			bool is_hidden = false;
			for ( float t = 0.f; t < d && ! is_hidden; t += 0.1f )
			{
				const auto& solids = solids_[ index( p.x + dx * t / d, p.z + dz * t / d ) ];
				is_hidden = std::any_of( solids.begin(), solids.end(), [&] ( const auto& s ) { return s.first < p.y + 0.8f && s.second > p.y + 1.6f; } );
			}
			if ( is_hidden ) { continue; }
			for ( auto& f : columns_[ i ] ) { if ( std::abs( f.y - p.y ) < 1.f ) { f.is_open = false; } }
		}
	}

	const std::vector< std::vector< Face > >& columns() const { return columns_; }
	static int index( float x, float z ) { return to_cell( z ) * size + to_cell( x ); }
	static int to_cell( float v ) { return static_cast< int >( std::floor( ( v + size * cell * 0.5f ) / cell ) ); }
	static float to_world( int c ) { return ( c + 0.5f ) * cell - size * cell * 0.5f; }

private:
	std::vector< std::vector< Face > > columns_;
	std::vector< std::vector< std::pair< float, float > > > solids_;
};

/// 本物のファイル（media/chase/large.toml）から組み立てた配置
const Layout& layout()
{
	static const Layout l = make_large_layout( load_stage_file( ( std::filesystem::path( __FILE__ ).parent_path() / "../.." / LARGE_STAGE_FILE ).string() ) );
	return l;
}

constexpr float item_floor = large::item_level * large::storey;
constexpr float item_x = -0.7f, item_z = 0.f;

float gate_distance( const LargeWalk& w, const Rect& g ) { return w.distance( ( g.min_x + g.max_x ) * 0.5f, 0.f, ( g.min_z + g.max_z ) * 0.5f ); }

Layout without_beams()
{
	Layout l = layout();
	std::erase_if( l.blocks, [&] ( const Block& b ) { return std::any_of( l.beams.begin(), l.beams.end(), [&] ( const Beam& m ) { return m.rect.min_x == b.rect.min_x && m.rect.min_z == b.rect.min_z && m.top == b.top; } ); } );
	return l;
}

} // namespace

TEST( ChaseStageLayoutLarge, 広さは100m四方で_敵と門と隠れ場所がそろっている )
{
	const auto& l = layout();
	EXPECT_FLOAT_EQ( l.half, 50.f );
	EXPECT_EQ( l.gates.size(), 3u );
	EXPECT_EQ( l.gate_doors.size(), 3u );
	EXPECT_EQ( l.beams.size(), 3u );
	EXPECT_GE( l.enemies.size(), 9u );
	EXPECT_GE( l.hideouts.size(), 20u );
	EXPECT_GE( l.obstacles.size(), 2u * l.hideouts.size() ) << "中へ入れない障害物も、同じくらいの数だけある（1 つにつき、箱 2 個以上）";
	EXPECT_GE( l.cans.size(), 15u );
	EXPECT_GE( l.pots.size(), 6u );
	std::cout << "箱 " << l.blocks.size() << "・隠れ場所 " << l.hideouts.size() << "（屋根の上 " << std::count_if( l.hideouts.begin(), l.hideouts.end(), [] ( const Hideout& h ) { return h.floor > 1.f; } )
		<< "）・缶 " << l.cans.size() << "・鉢 " << l.pots.size() << "・敵の上り下り " << l.climbs.size() << "・見る所 " << l.lookouts.size() << " と屋根 " << l.roof_lookouts.size() << "\n";
}

TEST( ChaseStageLayoutLarge, 消費する物も細い渡り道も使わず無傷で_開始から品物へ_品物から3つの門へ行ける )
{
	LargeWalk walk( without_beams() );
	walk.walk_from( layout().spawn.x, layout().spawn.y, layout().spawn.z );
	EXPECT_GT( walk.distance( item_x, item_floor, item_z ), 0.f );
	std::cout << "開始 → 品物 " << walk.distance( item_x, item_floor, item_z ) << " m\n";

	walk.walk_from( item_x, item_floor, item_z );
	for ( const auto& g : layout().gates ) { EXPECT_GT( gate_distance( walk, g ), 0.f ); std::cout << "品物 → 門 " << gate_distance( walk, g ) << " m\n"; }
}

TEST( ChaseStageLayoutLarge, 品物の部屋へは_外階段でも鉄橋でも渡り道でも入れる )
{
	const auto& l = layout();
	// 鉄橋だけ・外階段だけ・渡り道だけを残しても、着ける
	auto drop = [&] ( Layout from, auto match ) { std::erase_if( from.blocks, match ); return from; };
	auto is_bridge = [] ( const Block& b ) { return b.paint == Paint::Iron && b.rect.min_x == -0.85f && b.rect.max_z == -5.5f && std::abs( b.top - item_floor ) < 0.01f; };
	auto is_tower_stairs = [] ( const Block& b ) { return b.paint == Paint::StairTread && b.rect.min_z > 5.4f && b.rect.max_z < 6.5f && std::abs( b.rect.min_x ) < 5.6f && b.top > storey_height; };
	ASSERT_TRUE( std::any_of( l.blocks.begin(), l.blocks.end(), is_bridge ) );
	ASSERT_TRUE( std::any_of( l.blocks.begin(), l.blocks.end(), is_tower_stairs ) );

	const Layout base = without_beams();
	const std::pair< const char*, Layout > ways[] = { { "外階段", drop( base, is_bridge ) }, { "鉄橋", drop( base, is_tower_stairs ) }, { "渡り道", drop( drop( l, is_bridge ), is_tower_stairs ) } };
	for ( const auto& [ name, way ] : ways )
	{
		LargeWalk walk( way );
		walk.walk_from( 7.f, 0.f, -28.f );
		EXPECT_GT( walk.distance( item_x, item_floor, item_z ), 0.f ) << name;
		std::cout << name << " : " << walk.distance( item_x, item_floor, item_z ) << " m\n";
	}
	LargeWalk none( drop( drop( base, is_bridge ), is_tower_stairs ) );
	none.walk_from( 7.f, 0.f, -28.f );
	EXPECT_LT( none.distance( item_x, item_floor, item_z ), 0.f );    // ほかに見落とした近道が無い
}

TEST( ChaseStageLayoutLarge, 高い塔へ歩いて上がれて_渡り道から落ちると助からない高さ )
{
	LargeWalk walk( without_beams(), {}, 0.2f );
	walk.walk_from( 7.f, 0.f, -28.f );
	for ( const auto& b : layout().beams )
	{
		const bool along_x = b.rect.max_x - b.rect.min_x > b.rect.max_z - b.rect.min_z;
		const float x = along_x ? ( b.rect.min_x < -5.f ? b.rect.min_x - 1.f : b.rect.max_x + 1.f ) : 0.f, z = along_x ? 0.f : b.rect.max_z + 1.f;
		EXPECT_GT( walk.distance( x, b.top, z ), 0.f ) << x << ", " << z;
		EXPECT_GT( b.top, 15.f );
		EXPECT_LT( along_x ? b.rect.max_z - b.rect.min_z : b.rect.max_x - b.rect.min_x, 0.7f );
	}
}

TEST( ChaseStageLayoutLarge, 路地はすべてつながり_要所を1つふさいでも3つの門へ行ける )
{
	const auto& l = layout();
	std::vector< Rect > closed = { { -100.f, -100.f, -99.f, -99.f } };    // 初めは、どこもふさがない
	for ( const auto& p : l.passages ) { closed.push_back( p ); }
	for ( const float x : { -35.f, -21.f, -7.f, 7.f, 21.f, 35.f } ) { for ( const float z : { -35.f, -21.f, 21.f, 35.f } ) { closed.push_back( { x - 1.3f, z - 1.3f, x + 1.3f, z + 1.3f } ); } }    // 路地の辻

	for ( const auto& c : closed )
	{
		LargeWalk walk( l, { c }, 0.3f );
		walk.walk_from( 10.2f, 0.f, 0.f, false );
		for ( std::size_t g = 0; g < l.gates.size(); ++g ) { EXPECT_GT( gate_distance( walk, l.gates[ g ] ), 0.f ) << "門 " << g << " : ふさいだ所 " << c.min_x << ", " << c.min_z; }

		// 地面に、入ったら出られない所が無い（隠れ場所や物のすき間は除く）
		int unreachable = 0;
		float where_x = 0.f, where_z = 0.f;
		for ( int i = 0; i < LargeWalk::size * LargeWalk::size; ++i )
		{
			const auto& f = walk.columns()[ i ].front();
			if ( f.is_open && f.distance < 0.f ) { ++unreachable; where_x = LargeWalk::to_world( i % LargeWalk::size ); where_z = LargeWalk::to_world( i / LargeWalk::size ); }
		}
		EXPECT_LT( unreachable * LargeWalk::cell * LargeWalk::cell, 2.f ) << "ふさいだ所 " << c.min_x << ", " << c.min_z << " 着けない所の例 " << where_x << ", " << where_z;
	}
}

TEST( ChaseStageLayoutLarge, 屋根の上のどこからも無傷で地面へ下りられて_行き止まりが無い )
{
	// 逆にたどる代わりに、屋根の見る所のそれぞれから、広場へ着けるかを調べる
	const auto& l = layout();
	LargeWalk walk( without_beams() );
	int count = 0;
	for ( std::size_t i = 0; i < l.roof_lookouts.size(); i += 2 )
	{
		const auto& p = l.roof_lookouts[ i ];
		walk.walk_from( p.x, p.y, p.z );
		EXPECT_GT( walk.distance( 10.2f, 0.f, 0.f ), 0.f ) << p.x << ", " << p.y << ", " << p.z;
		++count;
	}
	EXPECT_GT( count, 40 );
}

TEST( ChaseStageLayoutLarge, 地上のどこにいても歩いて30m以内に隠れ場所が2つ以上ある )
{
	const auto& l = layout();
	LargeWalk walk( l, {}, 0.3f );
	for ( const auto& h : l.hideouts )
	{
		walk.walk_from( 10.2f, 0.f, 0.f );
		if ( h.floor < 1.f ) { EXPECT_GT( walk.distance( h.exit.x, 0.f, h.exit.z ), 0.f ) << h.name << " " << h.exit.x << ", " << h.exit.z; }
	}
	std::vector< int > counts( LargeWalk::size * LargeWalk::size, 0 );
	for ( const auto& h : l.hideouts )
	{
		if ( h.floor > 1.f ) { continue; }
		walk.walk_from( h.exit.x, 0.f, h.exit.z, false );
		for ( std::size_t i = 0; i < counts.size(); ++i ) { const float d = walk.columns()[ i ].front().distance; if ( d >= 0.f && d <= 30.f ) { ++counts[ i ]; } }
	}
	walk.walk_from( 10.2f, 0.f, 0.f, false );
	int lacking = 0;
	for ( std::size_t i = 0; i < counts.size(); ++i )
	{
		if ( walk.columns()[ i ].front().distance >= 0.f && counts[ i ] < 2 && ++lacking % 400 == 1 ) { ADD_FAILURE() << counts[ i ] << " か所 : " << LargeWalk::to_world( static_cast< int >( i ) % LargeWalk::size ) << ", " << LargeWalk::to_world( static_cast< int >( i ) / LargeWalk::size ); }
	}
}

TEST( ChaseStageLayoutLarge, 敵の巡回と見張りの立つ所と_上り下りの両端は_立てる所にある )
{
	const auto& l = layout();
	const LargeWalk walk( l, {}, 0.3f );
	auto is_open = [&] ( const Point& p )
	{
		const auto& c = walk.columns()[ LargeWalk::index( p.x, p.z ) ];
		return std::any_of( c.begin(), c.end(), [&] ( const LargeWalk::Face& f ) { return f.is_open && std::abs( f.y - p.y ) < 0.25f; } );
	};
	for ( const auto& e : l.enemies )
	{
		for ( const auto& p : e.patrol ) { EXPECT_TRUE( is_open( p ) ) << "巡回 " << p.x << ", " << p.y << ", " << p.z; }
		for ( const auto& p : e.posts )  { EXPECT_TRUE( is_open( p.position ) && e.area.contains( p.position.x, p.position.z ) ) << "見張り " << p.position.x << ", " << p.position.z; }
	}
	for ( const auto& c : l.climbs )
	{
		EXPECT_TRUE( is_open( c.low ) )  << "下 " << c.low.x << ", " << c.low.y << ", " << c.low.z << " 種類 " << static_cast< int >( c.kind );
		EXPECT_TRUE( is_open( c.high ) ) << "上 " << c.high.x << ", " << c.high.y << ", " << c.high.z << " 種類 " << static_cast< int >( c.kind );
	}
	for ( const auto& p : l.lookouts ) { EXPECT_TRUE( is_open( p ) ) << "見る所 " << p.x << ", " << p.z; }
}

TEST( ChaseStageLayoutLarge, 巡回の道は_地上を歩いてひと回りできる )
{
	LargeWalk walk( layout(), {}, 0.45f );
	for ( const auto& e : layout().enemies )
	{
		for ( std::size_t i = 0; i < e.patrol.size(); ++i )
		{
			const auto& a = e.patrol[ i ];
			const auto& b = e.patrol[ ( i + 1 ) % e.patrol.size() ];
			walk.walk_from( a.x, a.y, a.z, false );
			const float d = walk.distance( b.x, b.y, b.z );
			EXPECT_GT( d, 0.f ) << a.x << ", " << a.z << " → " << b.x << ", " << b.z;
			EXPECT_LT( d, ( std::abs( a.x - b.x ) + std::abs( a.z - b.z ) ) * 1.6f + 4.f ) << a.x << ", " << a.z << " → " << b.x << ", " << b.z;
		}
	}
}

TEST( ChaseStageLayoutLarge, 屋根の見張りは_持ち場の間をまっすぐ歩ける )
{
	const LargeWalk walk( layout(), {}, 0.4f );
	for ( const auto& e : layout().enemies )
	{
		for ( std::size_t i = 0; i + 1 < e.posts.size() && e.kind != RobotKind::Gatekeeper; ++i )
		{
			const auto &a = e.posts[ i ].position, &b = e.posts[ i + 1 ].position;
			for ( float t = 0.f; t <= 1.f; t += 0.05f )
			{
				const float x = a.x + ( b.x - a.x ) * t, z = a.z + ( b.z - a.z ) * t;
				const auto& column = walk.columns()[ LargeWalk::index( x, z ) ];
				EXPECT_TRUE( std::any_of( column.begin(), column.end(), [&] ( const LargeWalk::Face& f ) { return f.is_open && std::abs( f.y - a.y ) < 0.05f; } ) ) << x << ", " << a.y << ", " << z;
			}
		}
	}
}

TEST( ChaseStageLayoutLarge, 開始の塔から_地上の巡回する道の多くが見渡せる )
{
	const auto& l = layout();
	const float eye[ 3 ] = { l.spawn.x + 0.4f, l.spawn.y + 1.5f, l.spawn.z + 0.4f };
	auto is_seen = [&] ( const Point& p )
	{
		const float to[ 3 ] = { p.x, p.y + 1.6f, p.z };
		for ( const auto& b : l.blocks )
		{
			if ( ! b.is_solid || b.paint == Paint::Iron ) { continue; }
			const float lo[ 3 ] = { b.rect.min_x, b.bottom, b.rect.min_z }, hi[ 3 ] = { b.rect.max_x, b.top, b.rect.max_z };
			float enter = 0.f, leave = 1.f;
			for ( int i = 0; i < 3; ++i )
			{
				const float d = to[ i ] - eye[ i ];
				if ( std::abs( d ) < 1e-5f ) { if ( eye[ i ] < lo[ i ] || eye[ i ] > hi[ i ] ) { enter = 2.f; } continue; }
				const float p0 = ( lo[ i ] - eye[ i ] ) / d, p1 = ( hi[ i ] - eye[ i ] ) / d;
				enter = std::max( enter, std::min( p0, p1 ) );
				leave = std::min( leave, std::max( p0, p1 ) );
			}
			if ( enter < leave ) { return false; }
		}
		return true;
	};
	int seen_enemies = 0;
	for ( std::size_t e = 0; e < l.enemies.size(); ++e )
	{
		const auto& plan = l.enemies[ e ];
		int seen = 0, count = 0;
		for ( const auto& p : plan.posts ) { ++count; if ( is_seen( p.position ) ) { ++seen; } }
		for ( std::size_t i = 0; i < plan.patrol.size(); ++i )
		{
			const auto& a = plan.patrol[ i ];
			const auto& b = plan.patrol[ ( i + 1 ) % plan.patrol.size() ];
			for ( float t = 0.f; t < 1.f; t += 0.05f ) { ++count; if ( is_seen( { a.x + ( b.x - a.x ) * t, a.y, a.z + ( b.z - a.z ) * t } ) ) { ++seen; } }
		}
		std::cout << "敵 " << e << " の見える割合 " << 100 * seen / count << "%\n";
		if ( seen > 0 ) { ++seen_enemies; }
	}
	EXPECT_GE( seen_enemies, 5 );
}

TEST( ChaseStageLayoutLarge, 色の違う箱の面が同じ位置で重ならない )
{
	const auto& l = layout();
	std::vector< Block > blocks = l.blocks;
	std::erase_if( blocks, [] ( const Block& b ) { return ! b.is_visible; } );
	blocks.insert( blocks.end(), l.gate_doors.begin(), l.gate_doors.end() );
	blocks.insert( blocks.end(), l.trap_marks.begin(), l.trap_marks.end() );
	struct Box { float min[ 3 ], max[ 3 ]; };
	auto to_box = [] ( const Block& b ) { return Box{ { b.rect.min_x, b.bottom, b.rect.min_z }, { b.rect.max_x, b.top, b.rect.max_z } }; };
	std::sort( blocks.begin(), blocks.end(), [] ( const Block& a, const Block& b ) { return a.rect.min_x < b.rect.min_x; } );

	int count = 0;
	for ( std::size_t i = 0; i < blocks.size(); ++i )
	{
		const Box a = to_box( blocks[ i ] );
		for ( std::size_t j = i + 1; j < blocks.size() && blocks[ j ].rect.min_x < a.max[ 0 ] + 0.01f; ++j )
		{
			if ( blocks[ i ].paint == blocks[ j ].paint && blocks[ i ].skin == blocks[ j ].skin ) { continue; }
			const Box b = to_box( blocks[ j ] );
			for ( int axis = 0; axis < 3; ++axis )
			{
				bool overlaps = true;
				for ( int o = 0; o < 3; ++o ) { if ( o != axis && std::min( a.max[ o ], b.max[ o ] ) - std::max( a.min[ o ], b.min[ o ] ) < 0.001f ) { overlaps = false; } }
				if ( ! overlaps ) { continue; }
				const bool is_same = ( std::abs( a.min[ axis ] - b.min[ axis ] ) < 0.0035f && ! ( axis == 1 && a.min[ 1 ] < 0.005f ) ) || std::abs( a.max[ axis ] - b.max[ axis ] ) < 0.0035f;
				if ( is_same && ++count <= 12 )
				{
					ADD_FAILURE() << "軸 " << axis << " : 色 " << static_cast< int >( blocks[ i ].paint ) << "/" << static_cast< int >( blocks[ i ].skin ) << " (" << a.min[ 0 ] << "," << a.min[ 1 ] << "," << a.min[ 2 ] << ")-(" << a.max[ 0 ] << "," << a.max[ 1 ] << "," << a.max[ 2 ]
						<< ") と 色 " << static_cast< int >( blocks[ j ].paint ) << "/" << static_cast< int >( blocks[ j ].skin ) << " (" << b.min[ 0 ] << "," << b.min[ 1 ] << "," << b.min[ 2 ] << ")-(" << b.max[ 0 ] << "," << b.max[ 1 ] << "," << b.max[ 2 ] << ")";
				}
			}
		}
	}
	EXPECT_EQ( count, 0 );
}

TEST( ChaseStageLayoutLarge, 仕掛けは_踏まずに品物へも3つの門へも行ける )
{
	const auto& l = layout();
	std::vector< Rect > ground;
	for ( const auto& t : l.traps ) { if ( t.bottom < 1.f ) { ground.push_back( t.rect ); } }
	LargeWalk walk( l, ground, 0.2f );
	walk.walk_from( 10.2f, 0.f, 0.f );
	for ( const auto& g : l.gates ) { EXPECT_GT( gate_distance( walk, g ), 0.f ); }
	EXPECT_GT( walk.distance( item_x, item_floor, item_z ), 0.f );
}

TEST( ChaseStageLayoutLarge, 空き缶と植木鉢は床や棚に載っていて_触れずに3つの門へ行ける )
{
	const auto& l = layout();
	std::vector< Rect > avoid;
	for ( const auto& p : l.cans ) { avoid.push_back( { p.x - 0.42f, p.z - 0.42f, p.x + 0.42f, p.z + 0.42f } ); }
	for ( const auto& p : l.pots )
	{
		avoid.push_back( { p.position.x - 0.42f, p.position.z - 0.42f, p.position.x + 0.42f, p.position.z + 0.42f } );
		EXPECT_TRUE( std::any_of( l.blocks.begin(), l.blocks.end(), [&] ( const Block& b ) { return b.rect.contains( p.position.x, p.position.z ) && std::abs( b.top - p.position.y ) < 0.01f; } ) );
	}
	LargeWalk walk( l, avoid, 0.05f );
	walk.walk_from( 10.2f, 0.f, 0.f );
	for ( const auto& g : l.gates ) { EXPECT_GT( gate_distance( walk, g ), 0.f ); }
}

TEST( ChaseStageLayoutLarge, 橋の両端には_同じ高さの床がある )
{
	const auto& l = layout();
	const LargeWalk walk( l );
	int count = 0;
	for ( const auto& b : l.blocks )
	{
		if ( b.paint != Paint::Iron || ! b.is_solid || std::abs( b.top - b.bottom - 0.14f ) > 0.001f ) { continue; }
		++count;
		const bool along_x = b.rect.max_x - b.rect.min_x > b.rect.max_z - b.rect.min_z;
		const float cx = ( b.rect.min_x + b.rect.max_x ) * 0.5f, cz = ( b.rect.min_z + b.rect.max_z ) * 0.5f;
		for ( const float side : { -1.f, 1.f } )
		{
			const float x = along_x ? ( side < 0.f ? b.rect.min_x - 0.4f : b.rect.max_x + 0.4f ) : cx, z = along_x ? cz : ( side < 0.f ? b.rect.min_z - 0.4f : b.rect.max_z + 0.4f );
			const auto& column = walk.columns()[ LargeWalk::index( x, z ) ];
			EXPECT_TRUE( std::any_of( column.begin(), column.end(), [&] ( const LargeWalk::Face& f ) { return f.is_open && std::abs( f.y - b.top ) < 0.05f; } ) ) << x << ", " << b.top << ", " << z;
		}
	}
	EXPECT_GE( count, 15 );
}

TEST( ChaseStageLayoutLarge, 銃を撃つロボット_撃たないロボット_門番がそろっている )
{
	int counts[ 3 ] = {};
	for ( const auto& e : layout().enemies ) { ++counts[ static_cast< int >( e.kind ) ]; }
	EXPECT_GE( counts[ 0 ], 5 );
	EXPECT_GE( counts[ 1 ], 3 );
	EXPECT_EQ( counts[ 2 ], 11 );
}

TEST( ChaseStageLayoutLarge, 瓶は1か所の棚にだけあり_歩いて触れず_門番の横に聞こえて_近づく道から石で狙える )
{
	const auto& l = layout();
	ASSERT_EQ( l.bottles.size(), 3u );
	const auto guard = std::find_if( l.enemies.begin(), l.enemies.end(), [] ( const EnemyPlan& e ) { return e.kind == RobotKind::Gatekeeper && std::hypot( e.posts.front().position.x + 21.f, e.posts.front().position.z + 25.f ) < 0.1f; } );
	ASSERT_NE( guard, l.enemies.end() );
	const auto& post = guard->posts.front();
	for ( const auto& p : l.bottles )
	{
		EXPECT_TRUE( std::any_of( l.blocks.begin(), l.blocks.end(), [&] ( const Block& b ) { return b.rect.contains( p.position.x, p.position.z ) && std::abs( b.top - p.position.y ) < 0.01f; } ) ) << "棚に載っている";
		EXPECT_GT( p.position.y, 1.7f ) << "通るだけでは触れない";
		const float dx = p.position.x - post.position.x, dz = p.position.z - post.position.z, d = std::hypot( dx, dz );
		EXPECT_LT( d, 16.f ) << "割れる音が届く";
		// 門番が瓶の方を向くと、道の反対側（西の壁ぎわ）が見えている範囲から外れる
		EXPECT_LT( ( dx * -1.f ) / d, std::cos( guard->view_half_angle ) );
		// 南から近づく道（8m 手前の、目の高さ）から、間に何も無い
		const Point eye{ -21.4f, 1.5f, -33.f };
		for ( float t = 0.f; t < 0.97f; t += 0.01f )
		{
			const float x = eye.x + ( p.position.x - eye.x ) * t, y = eye.y + ( p.position.y + 0.15f - eye.y ) * t, z = eye.z + ( p.position.z - eye.z ) * t;
			for ( const auto& b : l.blocks ) { ASSERT_FALSE( b.rect.contains( x, z ) && y > b.bottom && y < b.top ) << x << ", " << y << ", " << z; }
		}
	}
}

TEST( ChaseStageLayoutLarge, 主な道は_どれも門番の目をそらさないと通れない )
{
	const auto& l = layout();
	std::vector< const EnemyPlan* > guards;
	for ( const auto& e : l.enemies ) { if ( e.kind == RobotKind::Gatekeeper && e.view_half_angle > 1.f ) { guards.push_back( & e ); } }
	ASSERT_EQ( guards.size(), 9u );
	for ( const auto* e : guards )
	{
		const auto& p = e->posts.front().position;
		EXPECT_EQ( e->posts.size(), 1u ) << "向きを変えない";
		EXPECT_GE( std::count_if( l.cans.begin(), l.cans.end(), [&] ( const auto& a ) { return std::hypot( a.x - p.x, a.z - p.z ) < 20.f; } ), 2 ) << "近くに空き缶がある " << p.x << ", " << p.z;
		EXPECT_TRUE( std::any_of( l.bells.begin(), l.bells.end(), [&] ( const Bell& b ) { return std::hypot( b.position.x - p.x, b.position.z - p.z ) < 24.f; } ) ) << "音の届く鐘がある " << p.x << ", " << p.z;
	}

	constexpr float range = 5.f;
	const Layout way = without_beams();

	// 3 つの門 : それぞれの門番の見ている所を通らないと、出られない
	for ( const auto& g : l.gates )
	{
		const float gx = ( g.min_x + g.max_x ) * 0.5f, gz = ( g.min_z + g.max_z ) * 0.5f;
		const auto guard = std::find_if( guards.begin(), guards.end(), [&] ( const auto* e ) { return std::hypot( e->posts.front().position.x - gx, e->posts.front().position.z - gz ) < 2.f; } );
		ASSERT_NE( guard, guards.end() );
		LargeWalk walk( way );
		walk.walk_from( item_x, item_floor, item_z );
		EXPECT_GT( gate_distance( walk, g ), 0.f );
		walk.close_seen( ** guard, range );
		walk.walk_from( item_x, item_floor, item_z );
		EXPECT_LT( gate_distance( walk, g ), 0.f ) << gx << ", " << gz;
	}

	// 品物の部屋 : 外階段と鉄橋の、片方の門番をやり過ごせば入れる。両方を避けるなら、細い渡り道だけ
	auto can_enter = [&] ( const Layout& stage, bool passes_stairs, bool passes_bridge )
	{
		LargeWalk walk( stage );
		for ( const auto* e : guards )
		{
			const auto& p = e->posts.front().position;
			if ( ( p.y == storey_height && ! passes_stairs ) || ( p.y == item_floor && ! passes_bridge ) ) { walk.close_seen( * e, range ); }
		}
		walk.walk_from( l.spawn.x, l.spawn.y, l.spawn.z );
		return walk.distance( item_x, item_floor, item_z ) > 0.f;
	};
	EXPECT_TRUE( can_enter( way, true, false ) );
	EXPECT_TRUE( can_enter( way, false, true ) );
	EXPECT_FALSE( can_enter( way, false, false ) );
	EXPECT_TRUE( can_enter( l, false, false ) ) << "細い渡り道";

	// 路地 : 門番の前から後ろへ、その路地を抜けられない（遠回りになる）
	int alleys = 0;
	for ( const auto* e : guards )
	{
		const auto& post = e->posts.front();
		const auto& p = post.position;
		if ( p.y > 0.1f || std::max( std::abs( p.x ), std::abs( p.z ) ) > 45.f ) { continue; }
		++alleys;
		const float dx = std::sin( post.yaw ), dz = std::cos( post.yaw );
		auto get_distance = [&] ( bool is_closed )
		{
			LargeWalk walk( way );
			if ( is_closed ) { walk.close_seen( * e, range ); }
			walk.walk_from( p.x + dx * 5.8f, 0.f, p.z + dz * 5.8f );
			return walk.distance( p.x - dx * 1.5f, 0.f, p.z - dz * 1.5f );
		};
		const float open = get_distance( false ), closed = get_distance( true );
		EXPECT_GT( open, 0.f );
		EXPECT_LT( open, 10.f );
		EXPECT_GT( closed, open + 10.f ) << p.x << ", " << p.z;
	}
	EXPECT_EQ( alleys, 4 );
}

TEST( ChaseStageLayoutLarge, 滑車は両端が立てる屋根で_滑る間に何にもぶつからない )
{
	const auto& l = layout();
	const LargeWalk walk( l, {}, 0.3f );
	ASSERT_EQ( l.ziplines.size(), 4u );
	for ( const auto& line : l.ziplines )
	{
		using blue_sky::ecs::RideComponent;
		for ( const bool is_start : { true, false } )
		{
			const auto& p = is_start ? line.from : line.to;
			const float hang = RideComponent::get_hang( is_start ? 0.f : 10.f );
			const auto& c = walk.columns()[ LargeWalk::index( p.x, p.z ) ];
			EXPECT_TRUE( std::any_of( c.begin(), c.end(), [&] ( const LargeWalk::Face& f ) { return f.is_open && std::abs( f.y - ( p.y - hang ) ) < 0.05f; } ) ) << "立てない : " << p.x << ", " << p.y - hang << ", " << p.z;
		}
		EXPECT_GT( line.from.y, line.to.y + 3.f );
		const float length = std::hypot( line.to.x - line.from.x, line.to.y - line.from.y, line.to.z - line.from.z );
		for ( float d = 0.f; d < length; d += 0.1f )
		{
			const float t = d / length, x = line.from.x + ( line.to.x - line.from.x ) * t, y = line.from.y + ( line.to.y - line.from.y ) * t - RideComponent::get_hang( d ), z = line.from.z + ( line.to.z - line.from.z ) * t;
			for ( const auto& b : l.blocks )
			{
				if ( b.is_solid && b.rect.contains( x, z, 0.3f ) && b.top > y + 0.02f && b.bottom < y + 1.7f ) { ADD_FAILURE() << "綱 " << line.from.x << ", " << line.from.z << " がぶつかる : " << x << ", " << y << ", " << z << " 物の上 " << b.top; d = length; break; }
			}
		}
	}
}

TEST( ChaseStageLayoutLarge, 鐘は_壁や柱の前の空中にあり_塔の上の大きな鐘は屋根の見張りみんなに聞こえる )
{
	const auto& l = layout();
	ASSERT_EQ( l.bells.size(), 7u );
	const auto& big = l.bells.back();
	for ( const auto& e : l.enemies )
	{
		if ( e.posts.empty() || e.kind == RobotKind::Gatekeeper ) { continue; }
		for ( const auto& post : e.posts ) { EXPECT_LT( std::hypot( post.position.x - big.position.x, post.position.y - big.position.y, post.position.z - big.position.z ), 10.f * big.loudness ); }
	}
	for ( const auto& bell : l.bells )
	{
		const auto& p = bell.position;
		EXPECT_TRUE( std::none_of( l.blocks.begin(), l.blocks.end(), [&] ( const Block& b ) { return b.rect.contains( p.x, p.z, 0.4f ) && b.bottom < p.y - 0.02f && b.top > ( std::max )( 2.5f, p.y - 2.5f ); } ) ) << p.x << ", " << p.z;
		EXPECT_TRUE( std::any_of( l.blocks.begin(), l.blocks.end(), [&] ( const Block& b ) { return b.is_solid && b.rect.contains( p.x, p.z, 0.9f ) && b.top > p.y && b.bottom < p.y; } ) ) << "支える壁 " << p.x << ", " << p.z;
	}
}

TEST( ChaseStageLayoutLarge, 残りの門番は_向きを変えるものと変えないものがいて_背中へ回れて_見ている所を通らずに門へ行ける )
{
	const auto& l = layout();
	std::vector< Rect > seen;
	std::vector< const EnemyPlan* > watches;
	int fixed = 0;
	for ( const auto& e : l.enemies )
	{
		if ( e.kind != RobotKind::Gatekeeper || e.view_half_angle > 1.f ) { continue; }
		watches.push_back( & e );
		if ( e.posts.size() > 1 ) { continue; }
		++fixed;
		// 向きを変えない門番の、見ている所（さえぎる物は考えない。気づかれる前に横切れる遠さは含めない）
		const auto& p = e.posts.front();
		for ( float dx = -14.f; dx <= 14.f; dx += 0.25f )
		{
			for ( float dz = -14.f; dz <= 14.f; dz += 0.25f )
			{
				const float d = std::hypot( dx, dz );
				if ( d < 14.f && d > 0.3f && ( dx * std::sin( p.yaw ) + dz * std::cos( p.yaw ) ) / d > 0.5f ) { const float sx = p.position.x + dx, sz = p.position.z + dz; seen.push_back( { sx - 0.13f, sz - 0.13f, sx + 0.13f, sz + 0.13f } ); }
			}
		}
	}
	EXPECT_EQ( fixed, 1 );
	EXPECT_EQ( watches.size() - fixed, 1u );

	LargeWalk walk( without_beams(), seen );
	walk.walk_from( item_x, item_floor, item_z );
	for ( const auto& g : l.gates ) { EXPECT_GT( gate_distance( walk, g ), 0.f ); }
	for ( const auto* e : watches )
	{
		const auto& p = e->posts.front();
		EXPECT_GT( walk.distance( p.position.x - std::sin( p.yaw ) * 1.f, p.position.y, p.position.z - std::cos( p.yaw ) * 1.f ), 0.f ) << "背中へ回れる " << p.position.x << ", " << p.position.z;
	}
}

TEST( ChaseStageLayoutLarge, 落ちている道具は_取れる床にあり_種類がそろい_開始の目の前に石がある )
{
	const auto small = make_layout();
	for ( const Layout* l : { & layout(), & small } )
	{
		int counts[ 4 ] = {};
		for ( const auto& p : l->pickups )
		{
			++counts[ static_cast< int >( p.kind ) ];
			const auto& at = p.position;
			const bool has_floor = at.y < 0.01f || std::any_of( l->blocks.begin(), l->blocks.end(), [&] ( const Block& b ) { return b.is_solid && b.rect.contains( at.x, at.z ) && std::abs( b.top - at.y ) < 0.03f; } );
			const bool is_buried = std::any_of( l->blocks.begin(), l->blocks.end(), [&] ( const Block& b ) { return b.is_solid && b.rect.contains( at.x, at.z, 0.1f ) && b.bottom < at.y + 0.2f && b.top > at.y + 0.05f; } );
			EXPECT_TRUE( has_floor && ! is_buried ) << at.x << ", " << at.y << ", " << at.z;
		}
		EXPECT_GE( counts[ 0 ], 5 );
		EXPECT_GE( counts[ 1 ], l == & small ? 2 : 3 );
		EXPECT_GE( counts[ 2 ], l == & small ? 2 : 3 );
		EXPECT_GE( counts[ 3 ], l == & small ? 1 : 3 );

		// 開始の向きの、画面の真ん中の近くに石が見える
		const auto& stone = l->pickups.front().position;
		const float dx = stone.x - l->spawn.x, dz = stone.z - l->spawn.z, d = std::hypot( dx, dz );
		EXPECT_LT( d, 2.5f );
		EXPECT_GT( ( dx * std::sin( l->spawn_yaw ) + dz * std::cos( l->spawn_yaw ) ) / d, std::cos( 0.2f ) );
		EXPECT_LT( std::abs( std::atan2( l->spawn.y + 1.5f - stone.y, d ) - l->spawn_pitch ), 0.45f );
	}
}

TEST( ChaseStageLayoutLarge, 屋上の作業場と門番の詰め所と屋根の住まいへは_歩いて行けて_道具がある )
{
	const auto& l = layout();
	LargeWalk walk( l );
	walk.walk_from( 10.2f, 0.f, 0.f );
	for ( const Rect& place : { Rect{ -47.7f, -14.3f, -43.f, -8.3f }, Rect{ 24.9f, -31.1f, 31.1f, -24.9f }, Rect{ 27.f, 41.f, 31.f, 43.7f } } )
	{
		int count = 0;
		for ( const auto& p : l.pickups )
		{
			if ( ! place.contains( p.position.x, p.position.z ) ) { continue; }
			++count;
			EXPECT_GT( walk.distance( p.position.x, p.position.y, p.position.z ), 0.f ) << p.position.x << ", " << p.position.z;
		}
		EXPECT_GE( count, 1 );
		EXPECT_GE( std::count_if( l.props.begin(), l.props.end(), [&] ( const Prop& p ) { return place.contains( p.position.x, p.position.z, 5.f ); } ), 4 );
	}
}

TEST( ChaseStageLayoutLarge, 窓のある建物は_どれも階の高さで積んである )
{
	// 窓は世界の高さで 1 階に 1 段ずつ並べるので、階の途中で終わると窓が切れる。通路の天井だけは、上の階の壁が続くので途中でよい
	int count = 0;
	auto to_floor = [] ( float y ) { return std::abs( y / large::storey - std::round( y / large::storey ) ); };
	for ( const auto& b : layout().blocks )
	{
		if ( b.skin != Skin::Facade || to_floor( b.top ) < 0.001f ) { count += b.skin == Skin::Facade; continue; }
		EXPECT_TRUE( std::any_of( layout().blocks.begin(), layout().blocks.end(), [&] ( const Block& o ) {
			return o.skin == Skin::Facade && std::abs( o.bottom - b.top ) < 0.001f && o.rect.min_x <= b.rect.min_x && o.rect.max_x >= b.rect.max_x && o.rect.min_z <= b.rect.min_z && o.rect.max_z >= b.rect.max_z; } ) ) << b.top;
	}
	EXPECT_GT( count, 20 );
}
