#include "pch.h"

#include <filesystem>
#include <blue_sky/chase/ChaseHideoutInterior.h>
#include <blue_sky/chase/ChaseStageLayout.h>
#include <blue_sky/chase/ChaseStageLayoutLarge.h>
#include <blue_sky/ai/JumpArc.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <vector>

namespace
{

using namespace blue_sky::chase_stage;

/// 配置を細かい升目にして、地面を歩いて行ける所と道のりを調べる
class WalkGrid
{
public:
	static constexpr float cell = 0.1f;
	static constexpr float agent_radius = 0.5f;     ///< 敵の navmesh と同じ半径
	static constexpr int size = 300;                ///< 30m 四方（外壁の外まで）

	/// closed の所と、（人が静かに歩けるかを見るなら）仕掛けの所は通れないものとする
	explicit WalkGrid( const Layout& layout, const Rect* closed = nullptr, bool avoids_traps = false, float radius = agent_radius )
		: is_blocked_( size * size, false )
	{
		for ( int i = 0; i < size * size; ++i )
		{
			const float x = to_world( i % size ), z = to_world( i / size );

			for ( const auto& b : layout.blocks )
			{
				if ( b.blocks_path && b.rect.contains( x, z, radius ) ) { is_blocked_[ i ] = true; }
			}

			if ( closed && closed->contains( x, z ) ) { is_blocked_[ i ] = true; }

			for ( const auto& t : layout.traps )
			{
				if ( avoids_traps && t.rect.contains( x, z ) ) { is_blocked_[ i ] = true; }
			}
		}
	}

	/// 始点から歩いた道のり（m）。着けない所は負
	std::vector< float > distances_from( float x, float z ) const
	{
		std::vector< float > d( size * size, -1.f );
		std::deque< int > queue = { index( x, z ) };
		d[ queue.front() ] = 0.f;

		while ( ! queue.empty() )
		{
			const int i = queue.front();
			queue.pop_front();
			const int cx = i % size, cz = i / size;

			for ( const auto& [ dx, dz ] : { std::pair{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } } )
			{
				const int nx = cx + dx, nz = cz + dz;
				if ( nx < 0 || nz < 0 || nx >= size || nz >= size ) { continue; }

				const int n = nz * size + nx;
				if ( is_blocked_[ n ] || d[ n ] >= 0.f ) { continue; }

				d[ n ] = d[ i ] + cell;
				queue.push_back( n );
			}
		}

		return d;
	}

	bool is_blocked( int i ) const { return is_blocked_[ i ]; }

	static int index( float x, float z ) { return to_cell( z ) * size + to_cell( x ); }
	static float to_world( int c ) { return ( c + 0.5f ) * cell - size * cell * 0.5f; }

private:
	static int to_cell( float v ) { return static_cast< int >( std::floor( ( v + size * cell * 0.5f ) / cell ) ); }

	std::vector< bool > is_blocked_;
};

float gate_distance( const std::vector< float >& d, const Rect& gate )
{
	return d[ WalkGrid::index( ( gate.min_x + gate.max_x ) * 0.5f, ( gate.min_z + gate.max_z ) * 0.5f ) ];
}

// 品物のそば（台の西側。屋根の穴の下）
constexpr float item_x = -0.5f, item_z = 0.f;

/// 門を外から回り込めないよう、外壁の外は歩けないものとして、3 つの門の手前で測る
Layout make_closed_outside()
{
	auto l = make_layout();
	constexpr float a = inner_half + 0.6f, b = 16.f;
	for ( const Rect& r : { Rect{ -b, a + 0.6f, b, b }, Rect{ -b, -b, b, -a - 0.6f }, Rect{ a + 0.6f, -b, b, b }, Rect{ -b, -b, -a - 0.6f, b } } )
	{
		l.blocks.push_back( { r, 0.f, 1.f, Paint::OuterWall } );
	}
	return l;
}

} // namespace

TEST( ChaseStageLayout, 品物から_3_つの門すべてへ歩いて行ける )
{
	const auto l = make_closed_outside();
	const auto d = WalkGrid( l ).distances_from( item_x, item_z );

	ASSERT_EQ( l.gates.size(), 3u );
	for ( const auto& g : l.gates ) { EXPECT_GT( gate_distance( d, g ), 0.f ); }
}

TEST( ChaseStageLayout, 北の門がいちばん近い )
{
	const auto l = make_closed_outside();
	const auto d = WalkGrid( l ).distances_from( item_x, item_z );

	EXPECT_LT( gate_distance( d, l.gates[ 0 ] ), gate_distance( d, l.gates[ 1 ] ) );
	EXPECT_LT( gate_distance( d, l.gates[ 0 ] ), gate_distance( d, l.gates[ 2 ] ) );
}

TEST( ChaseStageLayout, 要所のどれか_1_つをふさいでも_3_つの門へ行けて行き止まりもできない )
{
	const auto l = make_closed_outside();

	for ( std::size_t p = 0; p < l.passages.size(); ++p )
	{
		const WalkGrid grid( l, & l.passages[ p ] );
		const auto d = grid.distances_from( item_x, item_z );

		for ( std::size_t g = 0; g < l.gates.size(); ++g )
		{
			EXPECT_GT( gate_distance( d, l.gates[ g ] ), 0.f ) << "要所 " << p << " をふさぐと、門 " << g << " へ行けない";
		}

		// 閉じ込められる所が無い（歩ける升目のうち、着けない所の広さ）
		int unreachable = 0;
		for ( int i = 0; i < WalkGrid::size * WalkGrid::size; ++i )
		{
			const float x = WalkGrid::to_world( i % WalkGrid::size ), z = WalkGrid::to_world( i / WalkGrid::size );
			const bool is_inside = std::abs( x ) < inner_half && std::abs( z ) < inner_half;
			if ( is_inside && ! grid.is_blocked( i ) && d[ i ] < 0.f ) { ++unreachable; }
		}
		EXPECT_LT( unreachable * WalkGrid::cell * WalkGrid::cell, 0.5f ) << "要所 " << p << " をふさぐと、閉じ込められる所ができる";
	}
}

TEST( ChaseStageLayout, 中庭を通ると西の門への道が短くなる )
{
	const auto l = make_closed_outside();
	const Rect* courtyard = & l.passages[ l.passages.size() - 2 ];

	const float with_courtyard    = gate_distance( WalkGrid( l ).distances_from( item_x, item_z ), l.gates[ 2 ] );
	const float without_courtyard = gate_distance( WalkGrid( l, courtyard ).distances_from( item_x, item_z ), l.gates[ 2 ] );

	EXPECT_LT( with_courtyard + 2.f, without_courtyard );
	std::cout << "西の門まで : 中庭を通る " << with_courtyard << " m・通らない " << without_courtyard << " m\n";
}

TEST( ChaseStageLayout, 開始の位置は屋根の上で_品物の台には手が届く )
{
	const auto l = make_layout();
	bool is_on_roof = false;
	for ( const auto& b : l.blocks )
	{
		if ( b.is_solid && b.rect.contains( l.spawn.x, l.spawn.z ) ) { is_on_roof = std::abs( b.top - l.spawn.y ) < 0.2f; }
	}
	EXPECT_TRUE( is_on_roof );
	EXPECT_LT( std::hypot( l.item.x - item_x, l.item.z - item_z ), 1.6f );
}

TEST( ChaseStageLayout, 開始の展望塔はどの屋根より高く_敵の巡回する道の4辺と屋根の見張りが見える )
{
	const auto l = make_layout();
	for ( const float roof : { 3.f, 3.5f, 4.3f, 4.6f } ) { EXPECT_GT( l.spawn.y, roof + 5.f ); }

	// 目の高さから、敵の体（高さ 1.3m）までの間に、箱が無いか
	// 開始の屋上の、中央の側の縁に立ったときの目
	const float eye[ 3 ] = { -5.88f, l.spawn.y + 1.5f, 3.88f };
	auto is_seen = [&] ( float x, float y, float z )
	{
		const float to[ 3 ] = { x, y, z };
		for ( const auto& b : l.blocks )
		{
			if ( ! b.is_solid || b.paint == Paint::Iron ) { continue; }    // 手すりは、間から見える
			const float lo[ 3 ] = { b.rect.min_x, b.bottom, b.rect.min_z }, hi[ 3 ] = { b.rect.max_x, b.top, b.rect.max_z };
			float enter = 0.f, leave = 1.f;
			for ( int i = 0; i < 3; ++i )
			{
				const float d = to[ i ] - eye[ i ];
				if ( std::abs( d ) < 1e-5f ) { if ( eye[ i ] < lo[ i ] || eye[ i ] > hi[ i ] ) { enter = 2.f; } continue; }
				const float p = ( lo[ i ] - eye[ i ] ) / d, q = ( hi[ i ] - eye[ i ] ) / d;
				enter = ( std::max )( enter, ( std::min )( p, q ) );
				leave = ( std::min )( leave, ( std::max )( p, q ) );
			}
			if ( enter < leave ) { return false; }
		}
		return true;
	};

	// 巡回の道の 4 辺（品物の建物のまわり）を、辺ごとに数える
	ASSERT_EQ( l.enemies[ 0 ].patrol.size(), 6u );
	const std::pair< std::size_t, std::size_t > sides[] = { { 0, 1 }, { 1, 3 }, { 3, 4 }, { 4, 0 } };    // 東・北・西・南
	int all = 0, seen = 0;
	for ( const auto& [ from, to ] : sides )
	{
		const auto& a = l.enemies[ 0 ].patrol[ from ];
		const auto& b = l.enemies[ 0 ].patrol[ to ];
		int part = 0;
		for ( int k = 0; k < 80; ++k )
		{
			const float t = ( k + 0.5f ) / 80.f;
			if ( is_seen( a.x + ( b.x - a.x ) * t, 1.3f, a.z + ( b.z - a.z ) * t ) ) { ++part; }
		}
		EXPECT_GT( part, 40 ) << from << " 番目の角からの辺が、半分も見えない";
		all += 80;
		seen += part;
	}
	EXPECT_GT( seen, all * 7 / 10 );
	for ( const auto& p : l.enemies[ 1 ].posts ) { EXPECT_TRUE( is_seen( p.position.x, p.position.y + 1.3f, p.position.z ) ) << p.position.x << ", " << p.position.z; }
	std::cout << "展望塔から見える巡回の道 : " << seen * 100 / all << " %\n";
}

// 人の半径（プレイヤーのカプセル）
constexpr float player_radius = 0.3f;

TEST( ChaseStageLayout, 南の入口は床スイッチを踏まずに通れて_北の入口は必ずセンサーに触れる )
{
	const auto l = make_closed_outside();
	const Rect south = { -1.f, -3.f, 1.f, -2.6f };

	const auto quiet = WalkGrid( l, nullptr, true, player_radius ).distances_from( 4.25f, -4.25f );
	EXPECT_GT( quiet[ WalkGrid::index( item_x, item_z ) ], 0.f );

	// 南をふさぐと、地上から静かには入れない
	const auto north_only = WalkGrid( l, & south, true, player_radius ).distances_from( 4.25f, -4.25f );
	EXPECT_LT( north_only[ WalkGrid::index( item_x, item_z ) ], 0.f );
}

TEST( ChaseStageLayout, 東と西の門へは静かに行けて_北の門は必ずセンサーに触れる )
{
	const auto l = make_closed_outside();
	const auto d = WalkGrid( l, nullptr, true, player_radius ).distances_from( item_x, item_z );

	EXPECT_LT( gate_distance( d, l.gates[ 0 ] ), 0.f );
	EXPECT_GT( gate_distance( d, l.gates[ 1 ] ), 0.f );
	EXPECT_GT( gate_distance( d, l.gates[ 2 ] ), 0.f );
}

TEST( ChaseStageLayout, 中庭の近道は床スイッチを踏まずに抜けられる )
{
	const auto l = make_closed_outside();
	const Rect* courtyard = & l.passages[ l.passages.size() - 2 ];

	const float through = gate_distance( WalkGrid( l, nullptr, true, player_radius ).distances_from( item_x, item_z ), l.gates[ 2 ] );
	const float around  = gate_distance( WalkGrid( l, courtyard, true, player_radius ).distances_from( item_x, item_z ), l.gates[ 2 ] );
	EXPECT_LT( through, around );
}

TEST( ChaseStageLayout, どこにいても歩いて22m以内に隠れ場所が2つ以上ある )
{
	const auto l = make_closed_outside();

	for ( float x = -12.f; x <= 12.f; x += 2.f )
	{
		for ( float z = -12.f; z <= 12.f; z += 2.f )
		{
			const auto d = WalkGrid( l, nullptr, false, player_radius ).distances_from( x, z );
			if ( d[ WalkGrid::index( item_x, item_z ) ] < 0.f ) { continue; }    // 壁や建物の中

			int count = 0;
			for ( const auto& h : l.hideouts )
			{
				const float to = d[ WalkGrid::index( h.exit.x, h.exit.z ) ];
				EXPECT_GE( to, 0.f );
				if ( to >= 0.f && to <= 22.f ) { ++count; }
			}
			EXPECT_GE( count, 2 ) << "場所 " << x << ", " << z;
		}
	}

}

/// 同じ向きの面が同じ位置で重なると、ちらつく（Z ファイティング）
TEST( ChaseStageLayout, 色の違う箱の面が同じ位置で重ならない )
{
	const auto l = make_layout();
	std::vector< Block > blocks = l.blocks;
	blocks.insert( blocks.end(), l.gate_doors.begin(), l.gate_doors.end() );
	blocks.insert( blocks.end(), l.trap_marks.begin(), l.trap_marks.end() );

	struct Box { float min[ 3 ], max[ 3 ]; };
	auto to_box = [] ( const Block& b ) { return Box{ { b.rect.min_x, b.bottom, b.rect.min_z }, { b.rect.max_x, b.top, b.rect.max_z } }; };

	for ( std::size_t i = 0; i < blocks.size(); ++i )
	{
		for ( std::size_t j = i + 1; j < blocks.size(); ++j )
		{
			if ( blocks[ i ].paint == blocks[ j ].paint ) { continue; }
			const Box a = to_box( blocks[ i ] ), b = to_box( blocks[ j ] );

			for ( int axis = 0; axis < 3; ++axis )
			{
				bool overlaps = true;
				for ( int other = 0; other < 3; ++other )
				{
					if ( other != axis && std::min( a.max[ other ], b.max[ other ] ) - std::max( a.min[ other ], b.min[ other ] ) < 0.001f ) { overlaps = false; }
				}
				if ( ! overlaps ) { continue; }

				const bool is_same_min = std::abs( a.min[ axis ] - b.min[ axis ] ) < 0.005f && ! ( axis == 1 && a.min[ 1 ] < 0.005f );    // 床に付いた底は見えない
				const bool is_same_max = std::abs( a.max[ axis ] - b.max[ axis ] ) < 0.005f;
				EXPECT_FALSE( is_same_min || is_same_max )
					<< "軸 " << axis << " : 色 " << static_cast< int >( blocks[ i ].paint ) << " (" << a.min[ 0 ] << "," << a.min[ 1 ] << "," << a.min[ 2 ] << ")-(" << a.max[ 0 ] << "," << a.max[ 1 ] << "," << a.max[ 2 ]
					<< ") と 色 " << static_cast< int >( blocks[ j ].paint ) << " (" << b.min[ 0 ] << "," << b.min[ 1 ] << "," << b.min[ 2 ] << ")-(" << b.max[ 0 ] << "," << b.max[ 1 ] << "," << b.max[ 2 ] << ")";
			}
		}
	}
}

namespace
{

/// 立てる面（地面と、箱の上の面）を歩く・低い段を上がる・無傷で飛び降りるだけでたどる。傘も、すき間を跳び越すことも使わない
class SurfaceWalk
{
public:
	static constexpr float cell = 0.25f;
	static constexpr int size = 120;

	/// 上がれる段の高さ（階段は歩いて、南の屋根の踏み台 0.4m は跳んで上がる）
	static constexpr float max_step = 0.41f;

	explicit SurfaceWalk( const Layout& l ) : blocks_( l.blocks )
	{
		heights_.resize( size * size );
		for ( int i = 0; i < size * size; ++i )
		{
			const float x = to_world( i % size ), z = to_world( i / size );
			std::vector< float > tops = { 0.f };
			for ( const auto& b : blocks_ ) { if ( b.is_solid && b.rect.contains( x, z ) ) { tops.push_back( b.top ); } }
			for ( const float top : tops ) { if ( has_headroom( x, z, top ) ) { heights_[ i ].push_back( top ); } }
		}
	}

	/// (x, y, z) から着ける面。[升目][面の番号]
	std::vector< std::vector< bool > > reach_from( float x, float y, float z ) const
	{
		constexpr float safe_drop = 3.2f;    // 着地が 8m/s まで（FallDamageSystem の safe_speed）

		std::vector< std::vector< bool > > reached( heights_.size() );
		for ( std::size_t i = 0; i < heights_.size(); ++i ) { reached[ i ].assign( heights_[ i ].size(), false ); }

		std::vector< std::pair< int, int > > queue;
		const int start = index( x, z );
		for ( std::size_t k = 0; k < heights_[ start ].size(); ++k )
		{
			if ( std::abs( heights_[ start ][ k ] - y ) < 0.2f ) { reached[ start ][ k ] = true; queue.push_back( { start, static_cast< int >( k ) } ); }
		}

		for ( std::size_t head = 0; head < queue.size(); ++head )
		{
			const auto [ i, k ] = queue[ head ];
			const float h = heights_[ i ][ k ];
			for ( const auto& [ dx, dz ] : { std::pair{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } } )
			{
				const int nx = i % size + dx, nz = i / size + dz;
				if ( nx < 0 || nz < 0 || nx >= size || nz >= size ) { continue; }

				const int n = nz * size + nx;
				for ( std::size_t m = 0; m < heights_[ n ].size(); ++m )
				{
					const float to = heights_[ n ][ m ];
					if ( reached[ n ][ m ] || to > h + max_step || to < h - safe_drop ) { continue; }
					if ( to < h && ! has_headroom( to_world( nx ), to_world( nz ), h ) ) { continue; }    // 壁を突き抜けて下りない

					reached[ n ][ m ] = true;
					queue.push_back( { n, static_cast< int >( m ) } );
				}
			}
		}

		return reached;
	}

	bool is_reached( const std::vector< std::vector< bool > >& reached, float x, float y, float z ) const
	{
		const int i = index( x, z );
		for ( std::size_t k = 0; k < heights_[ i ].size(); ++k ) { if ( std::abs( heights_[ i ][ k ] - y ) < 0.2f && reached[ i ][ k ] ) { return true; } }
		return false;
	}

private:
	bool has_headroom( float x, float z, float feet ) const
	{
		return std::none_of( blocks_.begin(), blocks_.end(), [&] ( const Block& b ) { return b.is_solid && b.rect.contains( x, z ) && b.top > feet + 0.01f && b.bottom < feet + 1.7f; } );
	}

	static int index( float x, float z ) { return to_cell( z ) * size + to_cell( x ); }
	static int to_cell( float v ) { return static_cast< int >( std::floor( ( v + size * cell * 0.5f ) / cell ) ); }
	static float to_world( int c ) { return ( c + 0.5f ) * cell - size * cell * 0.5f; }

	std::vector< Block > blocks_;
	std::vector< std::vector< float > > heights_;
};

} // namespace

TEST( ChaseStageLayout, 消費する物を使わず無傷で_開始の屋根から品物へ_品物から_3_つの門へ行ける )
{
	const auto l = make_closed_outside();
	const SurfaceWalk walk( l );

	EXPECT_TRUE( walk.is_reached( walk.reach_from( l.spawn.x, l.spawn.y, l.spawn.z ), item_x, 0.f, item_z ) );

	const auto from_item = walk.reach_from( item_x, 0.f, item_z );
	for ( const auto& g : l.gates ) { EXPECT_TRUE( walk.is_reached( from_item, ( g.min_x + g.max_x ) * 0.5f, 0.f, ( g.min_z + g.max_z ) * 0.5f ) ); }
}

TEST( ChaseStageLayout, 品物を取った後も_何度でも高い所へ上がれて_どの屋根からも無傷で下りられる )
{
	const auto l = make_closed_outside();
	const SurfaceWalk walk( l );
	const auto from_item = walk.reach_from( item_x, 0.f, item_z );

	struct Roof { const char* name; float x, y, z; bool is_reached_on_foot; };
	const Roof roofs[] = {
		{ "南の屋根", 1.f, 3.5f, -8.f, true },
		{ "南東の屋根", 9.f, 4.3f, -8.f, true },
		{ "南西の屋根", -4.5f, 4.6f, -7.f, true },
		{ "北東の屋根", 9.f, 4.3f, 4.f, false },    // 南東の屋根からは、路地を跳び越して渡る
		{ "中央の屋根", -1.6f, 4.3f, 2.f, false },
		{ "北西の屋根", -9.2f, 3.f, 6.f, false },
	};
	for ( const auto& r : roofs )
	{
		if ( r.is_reached_on_foot ) { EXPECT_TRUE( walk.is_reached( from_item, r.x, r.y, r.z ) ) << r.name << "へ上がれない"; }

		// 地面に下りた後、品物の所まで戻れる
		EXPECT_TRUE( walk.is_reached( walk.reach_from( r.x, r.y, r.z ), item_x, 0.f, item_z ) ) << r.name << "から無傷で下りられない";
	}
}

TEST( ChaseStageLayout, 高い屋根へは板か階段でしか上がれない )
{
	const auto l = make_layout();
	for ( const auto& p : l.planks )
	{
		EXPECT_GT( p.high.y - p.low.y, jump_height + 0.35f );    // 縁に 0.3m ほど乗り上げる分も足す。板が無くても跳べる高さなら、板の危険が選択にならない
		const float run = std::hypot( p.high.x - p.low.x, p.high.z - p.low.z );
		EXPECT_LT( ( p.high.y - p.low.y ) / run, 0.6f );        // 歩いて登れる傾き
	}

	// 階段は実際の寸法（1 段の高さ 15〜20cm・奥行き 28cm）。体の丸み（半径 0.3m）で乗り上げられるので、跳ばずに登れる
	int count = 0;
	float previous = 0.f;
	for ( const auto& b : l.blocks )
	{
		if ( b.paint != Paint::StairTread ) { continue; }
		const float rise = b.top > previous ? b.top - previous : b.top;    // 次の階段に移ったら、地面から
		EXPECT_GT( rise, 0.15f );
		EXPECT_LT( rise, 0.20f );
		previous = b.top;
		++count;
	}
	EXPECT_EQ( count, 24 + 20 );
}

TEST( ChaseStageLayout, 屋根の見張りは_屋根の上だけを歩き_持ち場ごとに違う方を見る )
{
	const auto l = make_layout();
	ASSERT_GE( l.enemies[ 1 ].posts.size(), 2u );
	bool looks_west = false, looks_south = false;
	for ( const auto& p : l.enemies[ 1 ].posts )
	{
		EXPECT_TRUE( l.enemies[ 1 ].area.contains( p.position.x, p.position.z ) );
		EXPECT_TRUE( std::any_of( l.blocks.begin(), l.blocks.end(), [&] ( const Block& b ) { return b.is_solid && b.rect.contains( p.position.x, p.position.z ) && std::abs( b.top - p.position.y ) < 0.05f; } ) );
		if ( p.stay > 0.f && std::sin( p.yaw ) < -0.8f ) { looks_west = true; }
		if ( p.stay > 0.f && std::cos( p.yaw ) < -0.8f ) { looks_south = true; }
	}
	EXPECT_TRUE( looks_west && looks_south );
}

TEST( ChaseStageLayout, しゃがむと通れる穴は_中庭から西の門への近道になる )
{
	const auto l = make_closed_outside();

	// 立ったまま（と敵）は通れない高さで、しゃがんだ体（0.9m）は通れる
	EXPECT_LT( crawl_height, 1.6f );
	EXPECT_GT( crawl_height, 0.95f );

	auto crouching = l;
	for ( auto& b : crouching.blocks ) { if ( b.bottom >= crawl_height - 0.01f ) { b.blocks_path = false; } }

	const float standing_way  = gate_distance( WalkGrid( l, nullptr, true, player_radius ).distances_from( item_x, item_z ), l.gates[ 2 ] );
	const float crouching_way = gate_distance( WalkGrid( crouching, nullptr, true, player_radius ).distances_from( item_x, item_z ), l.gates[ 2 ] );
	EXPECT_LT( crouching_way + 2.f, standing_way );
	std::cout << "西の門まで : しゃがんで穴を通る " << crouching_way << " m・立って歩く " << standing_way << " m\n";
}

TEST( ChaseStageLayout, 低い壁は_立つと頭が出て_しゃがむと隠れる高さで_跳び乗れない )
{
	const auto l = make_layout();
	EXPECT_GE( l.low_walls.size(), 3u );

	EXPECT_LT( low_wall_height, 1.3f );                   // 立った上半身
	EXPECT_GT( low_wall_height, 1.0f );                   // 敵の目・銃。これより低いと、しゃがんでも見下ろされる
	EXPECT_GT( low_wall_height, jump_height + 0.3f );
}

TEST( ChaseStageLayout, 敵が屋根へ上がる道の両端と_屋根で見て回る所は_立てる所にある )
{
	const auto layout = make_layout();

	/// そこに立ったときの足元の高さ。壁や煙突の中なら負
	auto floor_at = [&] ( const Point& p )
	{
		float floor = 0.f;
		for ( const auto& b : layout.blocks )
		{
			if ( ! b.is_solid || ! b.rect.contains( p.x, p.z ) ) { continue; }
			if ( b.top <= p.y + 0.3f )                          { floor = ( std::max )( floor, b.top ); }
			else if ( b.bottom < p.y + 1.5f )                   { return -1.f; }
		}
		return floor;
	};

	ASSERT_FALSE( layout.climbs.empty() );
	for ( const auto& c : layout.climbs )
	{
		EXPECT_NEAR( c.low.y,  floor_at( c.low ),  0.35f ) << c.low.x << ", " << c.low.z;
		EXPECT_NEAR( c.high.y, floor_at( c.high ), 0.35f ) << c.high.x << ", " << c.high.z;
		EXPECT_GE( c.high.y, c.low.y );
		if ( c.via ) { EXPECT_NEAR( c.via->y, floor_at( * c.via ), 0.05f ); }
	}

	ASSERT_FALSE( layout.roof_lookouts.empty() );
	for ( const auto& p : layout.roof_lookouts )
	{
		EXPECT_GT( p.y, 2.f );
		EXPECT_NEAR( p.y, floor_at( p ), 0.35f ) << p.x << ", " << p.z;
	}
}

TEST( ChaseStageLayout, 敵が跳ぶ道と飛び降りる道は_途中で壁や屋根にぶつからず_降りた所に立てる )
{
	const auto layout = make_layout();
	const WalkGrid grid( layout );
	const auto distances = grid.distances_from( -11.6f, 5.f );
	int jumps = 0;

	for ( const auto& c : layout.climbs )
	{
		if ( c.kind == Climb::Kind::Walk ) { continue; }
		++jumps;

		for ( const bool is_down : { true, false } )
		{
			if ( ! is_down && c.kind == Climb::Kind::Drop ) { continue; }
			const auto& a = is_down ? c.high : c.low;
			const auto& b = is_down ? c.low : c.high;
			const core::math::Vector from( a.x, a.y, a.z ), to( b.x, b.y, b.z );
			const float total = blue_sky::ai::jump_arc::duration( from, to );

			for ( float t = 0.f; t < total; t += 0.02f )
			{
				const auto p = blue_sky::ai::jump_arc::position( from, to, t );
				for ( const auto& block : layout.blocks )
				{
					const bool is_hit = block.is_solid && block.rect.contains( p.x(), p.z(), 0.25f ) && p.y() + 0.05f < block.top && p.y() + 1.5f > block.bottom;
					EXPECT_FALSE( is_hit ) << a.x << ", " << a.z << " → " << b.x << ", " << b.z << " : " << p.x() << ", " << p.y() << ", " << p.z();
					if ( is_hit ) { t = total; break; }
				}
			}
		}

		if ( c.kind == Climb::Kind::Drop ) { EXPECT_GE( distances[ WalkGrid::index( c.low.x, c.low.z ) ], 0.f ) << c.low.x << ", " << c.low.z; }
	}
	EXPECT_GE( jumps, 8 );
}

TEST( ChaseStageLayout, 空き缶と植木鉢は_床や棚に載っていて_触れずに品物から_3_つの門へ行ける )
{
	auto l = make_closed_outside();
	ASSERT_FALSE( l.cans.empty() );
	ASSERT_FALSE( l.pots.empty() );

	auto is_supported = [&] ( const Point& p )
	{
		if ( p.y < 0.01f ) { return true; }
		return std::any_of( l.blocks.begin(), l.blocks.end(), [&] ( const Block& b ) { return b.rect.contains( p.x, p.z ) && std::abs( b.top - p.y ) < 0.01f; } );
	};
	auto is_buried = [&] ( const Point& p ) { return std::any_of( l.blocks.begin(), l.blocks.end(), [&] ( const Block& b ) { return b.is_solid && b.rect.contains( p.x, p.z, 0.1f ) && b.bottom < p.y + 0.2f && b.top > p.y + 0.05f; } ); };

	for ( const auto& p : l.cans ) { EXPECT_TRUE( is_supported( p ) && ! is_buried( p ) ) << "空き缶 " << p.x << ", " << p.z; }
	for ( const auto& p : l.pots )
	{
		EXPECT_TRUE( is_supported( p.position ) && ! is_buried( p.position ) ) << "植木鉢 " << p.position.x << ", " << p.position.z;
		EXPECT_NEAR( std::hypot( p.fall_x, p.fall_z ), 1.f, 0.01f );
	}

	// 立って歩いても触れない広さだけ避ける
	auto avoid = [&] ( float x, float z ) { l.blocks.push_back( { { x - 0.42f, z - 0.42f, x + 0.42f, z + 0.42f }, 0.f, 0.1f, Paint::Cover } ); };
	for ( const auto& p : l.cans ) { avoid( p.x, p.z ); }
	for ( const auto& p : l.pots ) { if ( p.position.y < 1.6f ) { avoid( p.position.x, p.position.z ); } }
	const auto d = WalkGrid( l, nullptr, false, 0.01f ).distances_from( item_x, item_z );
	for ( const auto& gate : l.gates ) { EXPECT_GT( gate_distance( d, gate ), 0.f ); }
}

TEST( ChaseStageLayout, 隠れ場所の中からは_すき間のほかは外が見えない )
{
	const auto l = make_layout();
	for ( const auto& h : l.hideouts )
	{
		const auto parts = make_interior( h );
		if ( h.kind == HideoutKind::Tin ) { EXPECT_TRUE( parts.empty() ) << "外から見えている板の裏に、そのまま入る"; continue; }
		const float up = h.kind == HideoutKind::Car ? 0.9f : 0.35f;    // 車は、外から見える窓の高さまで見える
		const auto slit = get_slit( h );
		const float x = ( h.rect.min_x + h.rect.max_x ) * 0.5f, z = ( h.rect.min_z + h.rect.max_z ) * 0.5f;

		// 目から pitch の向きへ進んで、どれかに当たるか
		auto is_blocked = [&] ( float yaw, float pitch )
		{
			for ( float d = 0.05f; d < 2.f; d += 0.004f )
			{
				const float px = x + std::sin( yaw ) * std::cos( pitch ) * d, pz = z + std::cos( yaw ) * std::cos( pitch ) * d, py = h.eye_height + std::sin( pitch ) * d;
				if ( py < 0.f ) { return true; }
				for ( const auto& p : parts ) { if ( p.rect.contains( px, pz, 0.003f ) && py > p.bottom - 0.003f && py < p.top + 0.003f ) { return true; } }
			}
			return false;
		};

		EXPECT_LT( slit.bottom, h.eye_height );
		EXPECT_GT( slit.top, h.eye_height );
		int open = 0;
		for ( int i = 0; i < 24; ++i )
		{
			const float yaw = 6.2831853f * static_cast< float >( i ) / 24.f;
			EXPECT_TRUE( is_blocked( yaw, up ) ) << h.name << " 上 " << i;
			EXPECT_TRUE( is_blocked( yaw, -0.6f ) ) << h.name << " 下 " << i;
			open += ! is_blocked( yaw, h.has_lid ? -0.08f : 0.f );    // ふたのある所は、水平より少し下だけが見える
		}
		EXPECT_GE( open, 12 ) << h.name << " : すき間から、まわりが見える";
	}
}

TEST( ChaseStageLayout, トタン板の陰は_板で前がさえぎられ_板の間と脇から外が見える )
{
	for ( const auto& l : { make_layout(), make_large_layout( load_stage_file( ( std::filesystem::path( __FILE__ ).parent_path() / "../.." / LARGE_STAGE_FILE ).string() ) ) } )
	{
		int count = 0;
		for ( const auto& h : l.hideouts )
		{
			if ( h.kind != HideoutKind::Tin ) { continue; }
			++count;
			const float x = ( h.rect.min_x + h.rect.max_x ) * 0.5f, z = ( h.rect.min_z + h.rect.max_z ) * 0.5f, y = h.floor + h.eye_height;
			int blocked = 0;
			for ( int i = 0; i < 72; ++i )
			{
				const float yaw = 6.2831853f * static_cast< float >( i ) / 72.f;
				bool hits = false;
				for ( float d = 0.05f; d < 0.8f; d += 0.01f )
				{
					for ( const auto& b : l.blocks ) { hits = hits || ( b.paint == Paint::Hideout && b.skin == Skin::Tin && y > b.bottom && y < b.top && b.rect.contains( x + std::sin( yaw ) * d, z + std::cos( yaw ) * d ) ); }
				}
				blocked += hits;
			}
			EXPECT_GE( blocked, 14 ) << x << ", " << z;
			EXPECT_LE( blocked, 56 ) << x << ", " << z;
		}
		EXPECT_GE( count, 1 );
	}
}
