#pragma once

#include "ChaseStageLayout.h"

#include <blue_sky/ai/JumpArc.h>

#include <array>
#include <cstdint>

/**
 * 100m 四方の追いかけっこのステージ（enemy_ai_test_chase_large）の配置。26m のステージ（ChaseStageLayout.h）とは別の物
 *
 * 上から見た形（+z が北、+x が東）: 14m おきに 7 × 7 の区画。建物どうしの間は 2.5m の路地で、真ん中の 3 × 3 は広場
 *
 *   層 : 地面 → 2 階（3.2m）→ 3 階（6.4m）→ 屋上（9.6m）→ 高い塔（16m）
 *   1 階ぶん（3.2m）は、飛び降りても無傷。2 階ぶんはけがをする。塔の上から地面までは助からない
 *
 *   品物は、広場の真ん中の赤い塔の、9.6m の部屋にある。行き方は 3 つ
 *     - 広場から、塔の外階段（遠回りの要らない道。広場の巡回と、塔を回る敵に見られやすい）
 *     - 南の屋上から、鉄橋（見張りがいて、部屋の入口に光のセンサーがある）
 *     - 西・東・北の高い塔から、細い渡り道で塔のてっぺんへ下り、天窓から入る（仕掛けは無いが、風に押されて落ちると助からない）
 */
namespace blue_sky::chase_stage
{

namespace large
{

constexpr float storey   = storey_height;     ///< 1 階ぶんの高さ (m)
constexpr float pitch    = 14.f;     ///< 区画の間隔
constexpr float building = 5.75f;    ///< 建物の 1 辺の半分
constexpr float half     = 50.f;     ///< 外壁の内側の 1 辺の半分
constexpr float lower_strip = 5.4f;  ///< 段のある建物の、低い方の幅（階段が収まる）
constexpr float beam_width = 0.3f;   ///< 細い渡り道の幅。しゃがんで真ん中にいれば、風に吹かれても縁の手前で残る
constexpr float beam_level = 5.f;    ///< その高さ（階）
constexpr float item_level = 3.f;    ///< 品物の部屋の高さ（階）

/// 建物の一部で、上が平らな所（屋根）
struct Roof
{
	Rect rect;
	int level;
	int cell_x, cell_z;
};

struct Builder
{
	Layout l;
	std::vector< Roof > roofs;
	std::vector< Block > reserved;                 ///< 物を置かずに空けておく所（道・階段の口・敵が跳ぶ所）
	std::vector< std::array< float, 4 > > bridged; ///< 橋を架けた路地（跳び移る道は要らない）
	std::uint32_t seed = 20261229u;

	float random( float low, float high )
	{
		seed = seed * 1664525u + 1013904223u;
		return low + ( high - low ) * static_cast< float >( seed >> 8 ) / 16777216.f;
	}

	static float center( int cell ) { return ( cell - 3 ) * pitch; }
	static Rect cell_rect( int i, int j ) { return { center( i ) - building, center( j ) - building, center( i ) + building, center( j ) + building }; }
	static Rect around( float x, float z, float r ) { return { x - r, z - r, x + r, z + r }; }
	static bool overlaps( const Rect& a, const Rect& b, float margin = 0.f ) { return a.min_x < b.max_x + margin && b.min_x < a.max_x + margin && a.min_z < b.max_z + margin && b.min_z < a.max_z + margin; }

	/// 物や、空けておく所と重ならないか
	bool is_clear( const Rect& r, float bottom, float top, bool includes_reserved = true ) const
	{
		auto hits = [&] ( const Block& b ) { return overlaps( r, b.rect ) && bottom < b.top - 0.01f && b.bottom < top - 0.01f; };
		for ( const auto& b : l.blocks ) { if ( hits( b ) ) { return false; } }
		for ( const auto& b : reserved ) { if ( includes_reserved && hits( b ) ) { return false; } }
		return true;
	}

	/// その高さに、r の全体を支える床があるか（角と真ん中で調べる）
	bool has_floor( const Rect& r, float y ) const
	{
		if ( y < 0.01f ) { return true; }
		for ( const Point& p : { Point{ r.min_x, y, r.min_z }, Point{ r.max_x, y, r.min_z }, Point{ r.min_x, y, r.max_z }, Point{ r.max_x, y, r.max_z }, Point{ ( r.min_x + r.max_x ) * 0.5f, y, ( r.min_z + r.max_z ) * 0.5f } } )
		{
			if ( std::none_of( l.blocks.begin(), l.blocks.end(), [&] ( const Block& b ) { return b.is_solid && b.rect.contains( p.x, p.z ) && std::abs( b.top - y ) < 0.03f; } ) ) { return false; }
		}
		return true;
	}

	void reserve( const Rect& r, float bottom, float height = 2.2f ) { reserved.push_back( { r, bottom, bottom + height, Paint::Cover } ); }

	void add_solid( const Rect& r, float bottom, float top, Paint paint, Skin skin = Skin::Auto ) { l.blocks.push_back( { r, bottom, top, paint, true, bottom < 0.01f, skin } ); }

	/// 廊下（建物を通り抜ける、天井のある道）。floor : 何階か（0 が地面）
	struct Tunnel { int floor; bool along_x; float offset; };

	/// 中身の詰まった建物。廊下のある階だけ、くり抜く
	void add_mass( const Rect& r, int level, Paint paint, Skin skin, const std::vector< Tunnel >& tunnels )
	{
		constexpr float hall_half = 1.1f, hall_height = 2.55f;
		float bottom = 0.f;    // まだ積んでいない所の底
		for ( int floor = 0; floor < level; ++floor )
		{
			for ( const auto& t : tunnels )
			{
				if ( t.floor != floor ) { continue; }
				const float y = floor * storey, c = t.offset + ( t.along_x ? r.min_z + r.max_z : r.min_x + r.max_x ) * 0.5f;
				if ( y > bottom + 0.01f ) { add_solid( r, bottom, y, paint, skin ); }

				Rect a = r, b = r, hall = r;
				if ( t.along_x ) { a.max_z = hall.min_z = c - hall_half; b.min_z = hall.max_z = c + hall_half; }
				else             { a.max_x = hall.min_x = c - hall_half; b.min_x = hall.max_x = c + hall_half; }
				add_solid( a, y, y + hall_height, paint, skin );
				add_solid( b, y, y + hall_height, paint, skin );
				// 両端の口に、枠を付ける。枠の上の面は、天井の面とずらす
				constexpr float depth = 0.2f;
				Rect front = hall, back = hall;
				if ( t.along_x ) { front.max_x = hall.min_x + depth; back.min_x = hall.max_x - depth; }
				else             { front.max_z = hall.min_z + depth; back.min_z = hall.max_z - depth; }
				for ( const Rect& mouth : { front, back } ) { detail::add_door_frame( l, mouth, hall_height - 0.02f, y ); }
				reserve( { hall.min_x - 1.2f, hall.min_z - 1.2f, hall.max_x + 1.2f, hall.max_z + 1.2f }, y );
				if ( floor == 0 ) { l.passages.push_back( hall ); }
				l.lookouts.push_back( { ( hall.min_x + hall.max_x ) * 0.5f, y, ( hall.min_z + hall.max_z ) * 0.5f } );
				bottom = y + hall_height;
			}
		}
		l.blocks.push_back( { r, bottom, level * storey, paint, true, bottom < 0.01f, skin } );
	}

	/// 外階段と、敵がそこを通る道。x か z の大きい方へ上がる。side : 上り終えて折れる向き（-1 か 1）
	void add_stairs( float start, float side_min, float side_max, int from_level, int to_level, bool along_x, int side )
	{
		const float base = from_level * storey, height = ( to_level - from_level ) * storey;
		detail::add_stairs( l, start, side_min, side_max, height, along_x, -side, base );

		const float length = stair_tread * std::ceil( height / stair_step ), middle = ( side_min + side_max ) * 0.5f, inside = side > 0 ? side_max + 0.85f : side_min - 0.85f;
		const float end = start + length, top = to_level * storey;
		auto point = [&] ( float p, float y, float s ) { return along_x ? Point{ p, y, s } : Point{ s, y, p }; };
		auto rect = [&] ( float p0, float s0, float p1, float s1 ) { return along_x ? Rect{ p0, s0, p1, s1 } : Rect{ s0, p0, s1, p1 }; };
		l.climbs.push_back( { point( start - 0.6f, base, middle ), point( end - 0.6f, top, inside ), Climb::Kind::Walk, point( end - 0.16f, top, middle ) } );

		reserve( rect( start - 1.5f, side_min - 0.3f, start, side_max + 0.3f ), base );
		reserve( rect( start, side_min, end, side_max ), base, height + 2.f );
		reserve( rect( end - 1.8f, ( std::min )( inside, middle ) - 0.6f, end + 0.2f, ( std::max )( inside, middle ) + 0.6f ), top );
	}

	/// 段のある建物 : levels を、x か z の小さい方から並べる。段の境には、低い方の屋根に階段を付ける
	void add_building( int i, int j, bool along_x, const std::vector< int >& levels, Paint paint, Skin skin, const std::vector< Tunnel >& tunnels = {} )
	{
		const Rect cell = cell_rect( i, j );
		const std::size_t count = levels.size();
		const float from = along_x ? cell.min_x : cell.min_z, width = building * 2.f;
		std::vector< float > edges = { from };
		if ( count == 2 ) { edges.push_back( from + ( levels[ 0 ] < levels[ 1 ] ? lower_strip : width - lower_strip ) ); }
		if ( count == 3 ) { edges.push_back( from + ( levels[ 0 ] < levels[ 2 ] ? 3.7f : 4.1f ) ); edges.push_back( from + ( levels[ 0 ] < levels[ 2 ] ? 7.4f : 7.8f ) ); }
		edges.push_back( from + width );

		for ( std::size_t k = 0; k < count; ++k )
		{
			Rect r = cell;
			if ( along_x ) { r.min_x = edges[ k ]; r.max_x = edges[ k + 1 ]; }
			else           { r.min_z = edges[ k ]; r.max_z = edges[ k + 1 ]; }
			add_mass( r, levels[ k ], paint, skin, tunnels );
			roofs.push_back( { r, levels[ k ], i, j } );
		}

		for ( std::size_t k = 0; k + 1 < count; ++k )
		{
			const bool rises = levels[ k ] < levels[ k + 1 ];
			const float edge = edges[ k + 1 ];
			add_stairs( ( along_x ? cell.min_z : cell.min_x ) + 1.25f, rises ? edge - 0.9f : edge, rises ? edge : edge + 0.9f, ( std::min )( levels[ k ], levels[ k + 1 ] ), ( std::max )( levels[ k ], levels[ k + 1 ] ), ! along_x, rises ? 1 : -1 );
		}
	}

	/// 地面から、r の屋根へ上がる外階段。side : 建物のどちらの面か
	void add_ground_stairs( const Rect& r, int level, detail::Side side, float shift = 0.2f )
	{
		using detail::Side;
		switch ( side )
		{
		case Side::North: add_stairs( r.min_x + shift, r.max_z, r.max_z + 0.9f, 0, level, true, -1 ); break;
		case Side::South: add_stairs( r.min_x + shift, r.min_z - 0.9f, r.min_z, 0, level, true, 1 ); break;
		case Side::East:  add_stairs( r.min_z + shift, r.max_x, r.max_x + 0.9f, 0, level, false, -1 ); break;
		default:          add_stairs( r.min_z + shift, r.min_x - 0.9f, r.min_x, 0, level, false, 1 ); break;
		}
	}

	const Roof& roof( int i, int j, int level ) const
	{
		for ( const auto& r : roofs ) { if ( r.cell_x == i && r.cell_z == j && r.level == level ) { return r; } }
		return roofs.front();
	}

	/// 平らな橋。両側に、ひざの高さの手すりがある
	void add_bridge( const Rect& r, float top )
	{
		const bool along_x = r.max_x - r.min_x > r.max_z - r.min_z;
		l.blocks.push_back( { r, top - 0.14f, top, Paint::Iron, true, false } );
		l.iron_floors.push_back( { r, top } );
		if ( along_x )
		{
			detail::add_guard( l, { r.min_x + 0.02f, r.min_z + 0.01f, r.max_x - 0.02f, r.min_z + 0.05f }, top );
			detail::add_guard( l, { r.min_x + 0.02f, r.max_z - 0.05f, r.max_x - 0.02f, r.max_z - 0.01f }, top );
			reserve( { r.min_x - 1.4f, r.min_z, r.max_x + 1.4f, r.max_z }, top );
		}
		else
		{
			detail::add_guard( l, { r.min_x + 0.01f, r.min_z + 0.02f, r.min_x + 0.05f, r.max_z - 0.02f }, top );
			detail::add_guard( l, { r.max_x - 0.05f, r.min_z + 0.02f, r.max_x - 0.01f, r.max_z - 0.02f }, top );
			reserve( { r.min_x, r.min_z - 1.4f, r.max_x, r.max_z + 1.4f }, top );
		}
		bridged.push_back( { ( r.min_x + r.max_x ) * 0.5f, ( r.min_z + r.max_z ) * 0.5f, top, 0.f } );
	}

	/// 跳ぶ弧の途中で、壁や物にぶつからないか
	bool is_arc_free( const Point& a, const Point& b ) const
	{
		const core::math::Vector from( a.x, a.y, a.z ), to( b.x, b.y, b.z );
		const float total = ai::jump_arc::duration( from, to );
		for ( float t = 0.f; t < total; t += 0.03f )
		{
			const auto p = ai::jump_arc::position( from, to, t );
			for ( const auto& block : l.blocks )
			{
				if ( block.is_solid && block.rect.contains( p.x(), p.z(), 0.3f ) && p.y() + 0.05f < block.top && p.y() + 1.6f > block.bottom ) { return false; }
			}
		}
		return true;
	}
};

} // namespace large

inline Layout make_large_layout()
{
	using namespace detail;
	using namespace large;
	using Tunnel = Builder::Tunnel;

	Builder b;
	Layout& l = b.l;
	l.half = half;
	l.escape_half = half + 0.8f;
	l.goal = "赤い塔の上の部屋";
	l.gate_time = 25.f;
	l.alarm_radius = 34.f;

	const Paint sw = Paint::SouthWest, se = Paint::SouthEast, ne = Paint::NorthEast, nw = Paint::NorthWest;
	const Skin facade = Skin::Facade, brick = Skin::Auto;

	// --- 外壁と、3 つの門。門は路地の突き当たりにあり、緑の柱は外壁より高い ---
	constexpr float w0 = half, w1 = half + 0.6f, wall_height = 23.f, gate_height = 4.f;
	const Rect north_gate = { 5.75f, w0, 8.25f, w1 }, east_gate = { w0, -22.25f, w1, -19.75f }, west_gate = { -w1, 19.75f, -w0, 22.25f };
	l.gates = { north_gate, east_gate, west_gate };
	add( l, { -w1, w0, north_gate.min_x, w1 }, wall_height, Paint::OuterWall );
	add( l, { north_gate.max_x, w0, w1, w1 },  wall_height, Paint::OuterWall );
	add( l, { -w1, -w1, w1, -w0 },             wall_height, Paint::OuterWall );
	add( l, { w0, -w0, w1, east_gate.min_z },  wall_height, Paint::OuterWall );
	add( l, { w0, east_gate.max_z, w1, w0 },   wall_height, Paint::OuterWall );
	add( l, { -w1, -w0, -w0, west_gate.min_z }, wall_height, Paint::OuterWall );
	add( l, { -w1, west_gate.max_z, -w0, w0 },  wall_height, Paint::OuterWall );
	for ( const auto& g : l.gates )
	{
		const bool along_x = g.max_x - g.min_x > g.max_z - g.min_z;
		l.blocks.push_back( { g, gate_height, wall_height, Paint::OuterWall, true, false } );    // 門の上の壁
		constexpr float inset = 0.12f, width = 0.5f, out = 0.15f, height = wall_height + 2.f;
		l.gate_doors.push_back( { along_x ? Rect{ g.min_x, g.min_z + inset, g.max_x, g.max_z - inset } : Rect{ g.min_x + inset, g.min_z, g.max_x - inset, g.max_z }, 0.f, gate_height - 0.1f, Paint::GateDoor } );
		if ( along_x )
		{
			add_pillar( l, { g.min_x - width, g.min_z - out, g.min_x + 0.04f, g.max_z + out }, 0.f, height, Paint::Gate );
			add_pillar( l, { g.max_x - 0.04f, g.min_z - out, g.max_x + width, g.max_z + out }, 0.f, height, Paint::Gate );
			add_mark( l, { g.min_x + 0.02f, g.min_z + 0.02f, g.max_x - 0.02f, g.max_z + 4.f }, 0.f, 0.03f, Paint::Gate );
		}
		else
		{
			const float side = g.min_x > 0.f ? 1.f : -1.f;
			add_pillar( l, { g.min_x - out, g.min_z - width, g.max_x + out, g.min_z + 0.04f }, 0.f, height, Paint::Gate );
			add_pillar( l, { g.min_x - out, g.max_z - 0.04f, g.max_x + out, g.max_z + width }, 0.f, height, Paint::Gate );
			add_mark( l, { side > 0.f ? g.min_x + 0.02f : g.min_x - 4.f, g.min_z + 0.02f, side > 0.f ? g.max_x + 4.f : g.max_x - 0.02f, g.max_z - 0.02f }, 0.f, 0.03f, Paint::Gate );
		}
		b.reserve( { g.min_x - 3.f, g.min_z - 3.f, g.max_x + 3.f, g.max_z + 3.f }, 0.f );
	}

	// --- 建物。数字は屋根の階。並べて書いたものは、間の階段で上がれる ---
	constexpr bool x = true, z = false;
	// 南の列（開始の塔の東）
	b.add_building( 1, 0, x, { 1 }, sw, facade );
	b.add_building( 2, 0, x, { 1, 2 }, sw, brick );
	b.add_building( 3, 0, x, { 1 }, sw, facade, { { 0, x, 0.f } } );
	b.add_building( 4, 0, x, { 1, 3 }, se, facade, { { 1, x, 1.5f } } );
	b.add_building( 5, 0, x, { 3, 1 }, se, facade, { { 1, x, 1.5f } } );
	b.add_building( 6, 0, x, { 1 }, se, brick );

	b.add_building( 0, 1, z, { 1, 2 }, sw, facade );
	b.add_building( 1, 1, x, { 2, 1 }, sw, brick, { { 0, x, 2.f } } );
	b.add_building( 2, 1, x, { 1 }, sw, facade );
	b.add_building( 3, 1, z, { 1, 3 }, sw, facade );                       // 鉄橋のたもとの屋上
	b.add_building( 4, 1, z, { 2, 1 }, se, brick );
	b.add_building( 6, 1, z, { 2, 1 }, se, facade );

	b.add_building( 0, 2, z, { 2, 3 }, sw, brick );
	b.add_building( 1, 2, x, { 2, 1 }, sw, facade );
	b.add_building( 5, 2, x, { 1, 2 }, se, facade, { { 0, x, 0.f } } );
	b.add_building( 6, 2, z, { 1, 3 }, se, brick );

	b.add_building( 0, 3, x, { 1 }, nw, brick );
	b.add_building( 1, 3, x, { 1, 3, 5 }, nw, facade );                    // 西の高い塔
	b.add_building( 5, 3, x, { 5, 3, 1 }, ne, facade );                    // 東の高い塔
	b.add_building( 6, 3, x, { 1 }, ne, facade, { { 0, z, 0.f } } );

	b.add_building( 0, 4, z, { 1, 2 }, nw, facade );
	b.add_building( 1, 4, z, { 3, 2 }, nw, brick, { { 0, x, 0.f } } );
	b.add_building( 5, 4, x, { 2 }, ne, brick );
	b.add_building( 6, 4, z, { 2, 1 }, ne, facade );

	b.add_building( 0, 5, x, { 1 }, nw, brick, { { 0, x, 0.f } } );
	b.add_building( 1, 5, z, { 3, 1 }, nw, facade );
	b.add_building( 3, 5, z, { 5, 3, 1 }, ne, facade );                    // 北の高い塔
	b.add_building( 4, 5, x, { 1 }, ne, brick );
	b.add_building( 5, 5, z, { 2, 3 }, ne, facade, { { 1, x, 0.f } } );
	b.add_building( 6, 5, x, { 1 }, ne, brick );

	b.add_building( 0, 6, x, { 2, 1 }, nw, facade );
	b.add_building( 1, 6, x, { 1 }, nw, brick );
	b.add_building( 2, 6, z, { 1, 3 }, nw, facade, { { 1, x, 0.f } } );
	b.add_building( 3, 6, x, { 1 }, ne, brick );
	b.add_building( 4, 6, x, { 1, 2 }, ne, facade );
	b.add_building( 5, 6, x, { 1 }, ne, facade, { { 0, z, 0.f } } );
	b.add_building( 6, 6, z, { 1, 2 }, ne, brick );

	// 中庭のある建物 : 屋根は幅 2.6m の輪。中へは、向かい合わない 2 つの通り道から入る
	auto court = [&] ( int i, int j, Paint paint, Skin skin, bool opens_west )
	{
		constexpr float t = 2.6f;
		const Rect r = Builder::cell_rect( i, j );
		const Rect parts[] = { { r.min_x, r.min_z, r.max_x, r.min_z + t }, { r.min_x, r.max_z - t, r.max_x, r.max_z }, { r.min_x, r.min_z + t, r.min_x + t, r.max_z - t }, { r.max_x - t, r.min_z + t, r.max_x, r.max_z - t } };
		b.add_mass( parts[ 0 ], 1, paint, skin, {} );
		b.add_mass( parts[ 1 ], 1, paint, skin, { { 0, z, opens_west ? 1.5f : -1.5f } } );
		b.add_mass( parts[ 2 ], 1, paint, skin, opens_west ? std::vector< Tunnel >{ { 0, x, -1.2f } } : std::vector< Tunnel >{} );
		b.add_mass( parts[ 3 ], 1, paint, skin, opens_west ? std::vector< Tunnel >{} : std::vector< Tunnel >{ { 0, x, -1.2f } } );
		for ( const auto& p : parts ) { b.roofs.push_back( { p, 1, i, j } ); }
		add_mark( l, { r.min_x + t - 0.02f, r.min_z + t - 0.02f, r.max_x - t + 0.02f, r.max_z - t + 0.02f }, 0.f, 0.03f, Paint::Courtyard );
		l.lookouts.push_back( { Builder::center( i ), 0.f, Builder::center( j ) } );
	};
	court( 5, 1, se, brick, true );
	court( 2, 5, nw, brick, false );

	// 広場の角の小さい建物
	auto kiosk = [&] ( float cx, float cz, int level, Paint paint, Side side )
	{
		const Rect r = Builder::around( cx, cz, 3.5f );
		b.add_mass( r, level, paint, facade, {} );
		b.roofs.push_back( { r, level, cx < 0.f ? 2 : 4, cz < 0.f ? 2 : 4 } );
		b.add_ground_stairs( r, level, side );
	};
	kiosk( -15.f, -15.f, 1, sw, Side::West );
	kiosk( 15.f, -15.f, 1, se, Side::South );
	kiosk( -15.f, 15.f, 1, nw, Side::North );
	kiosk( 15.f, 15.f, 1, ne, Side::East );

	// 地面から上がる外階段
	b.add_ground_stairs( b.roof( 1, 0, 1 ).rect, 1, Side::North );
	b.add_ground_stairs( b.roof( 4, 0, 1 ).rect, 1, Side::North );
	b.add_ground_stairs( b.roof( 6, 0, 1 ).rect, 1, Side::West );
	b.add_ground_stairs( b.roof( 0, 1, 1 ).rect, 1, Side::East );
	b.add_ground_stairs( b.roof( 2, 1, 1 ).rect, 1, Side::North );
	b.add_ground_stairs( b.roof( 3, 1, 1 ).rect, 1, Side::East );
	b.add_ground_stairs( { 28.f - building, -28.f - building, 28.f + building, -28.f + building }, 1, Side::South );
	b.add_ground_stairs( b.roof( 1, 2, 1 ).rect, 1, Side::South );
	b.add_ground_stairs( b.roof( 5, 2, 1 ).rect, 1, Side::North );
	b.add_ground_stairs( b.roof( 6, 2, 1 ).rect, 1, Side::West );
	b.add_ground_stairs( b.roof( 0, 3, 1 ).rect, 1, Side::North );
	b.add_ground_stairs( b.roof( 1, 3, 1 ).rect, 1, Side::West, 3.f );
	b.add_ground_stairs( b.roof( 5, 3, 1 ).rect, 1, Side::East, 3.f );
	b.add_ground_stairs( b.roof( 0, 4, 1 ).rect, 1, Side::East );
	b.add_ground_stairs( b.roof( 6, 4, 1 ).rect, 1, Side::West );
	b.add_ground_stairs( b.roof( 0, 5, 1 ).rect, 1, Side::North );
	b.add_ground_stairs( { -14.f - building, 28.f - building, -14.f + building, 28.f + building }, 1, Side::South, 3.f );
	b.add_ground_stairs( b.roof( 3, 5, 1 ).rect, 1, Side::West, -1.6f );
	b.add_ground_stairs( b.roof( 4, 5, 1 ).rect, 1, Side::South );
	b.add_ground_stairs( b.roof( 1, 6, 1 ).rect, 1, Side::South );
	b.add_ground_stairs( b.roof( 5, 6, 1 ).rect, 1, Side::West );

	// --- 開始の塔（南西の角）。いちばん高く、町の全体と巡回が見渡せる。6 つの段を下りる。一度下りたら、上へは戻れない ---
	{
		const Rect cell = Builder::cell_rect( 0, 0 );
		const float mx = ( cell.min_x + cell.max_x ) * 0.5f, dz = building * 2.f / 3.f;
		constexpr int levels[ 3 ][ 2 ] = { { 6, 5 }, { 3, 4 }, { 2, 1 } };    // 南から北へ。小さい渦を描いて下りる
		for ( int row = 0; row < 3; ++row )
		{
			for ( int column = 0; column < 2; ++column )
			{
				const Rect r = { column ? mx : cell.min_x, cell.min_z + dz * row, column ? cell.max_x : mx, cell.min_z + dz * ( row + 1 ) };
				b.add_mass( r, levels[ row ][ column ], sw, facade, {} );
				b.reserve( r, levels[ row ][ column ] * storey );
				if ( levels[ row ][ column ] < 3 ) { b.roofs.push_back( { r, levels[ row ][ column ], 0, 0 } ); }
			}
		}
		// 最後の段から飛び降りる所には、物を置かない
		b.reserve( { cell.max_x, cell.min_z + dz * 1.6f, cell.max_x + 1.7f, cell.max_z + 1.7f }, 0.f );
		b.reserve( { cell.min_x, cell.max_z, cell.max_x + 1.7f, cell.max_z + 1.7f }, 0.f );

		// 手すり : 無傷で下りられる 1 段下の側だけ、開けておく
		const float top = 6.f * storey, zn = cell.min_z + dz;
		add_guard( l, { cell.min_x + 0.02f, cell.min_z + 0.02f, mx - 0.02f, cell.min_z + 0.07f }, top );
		add_guard( l, { cell.min_x + 0.02f, cell.min_z + 0.09f, cell.min_x + 0.07f, zn - 0.09f }, top );
		add_guard( l, { cell.min_x + 0.02f, zn - 0.07f, mx - 0.02f, zn - 0.02f }, top );
		add_guard( l, { mx + 0.02f, cell.min_z + 0.02f, cell.max_x - 0.02f, cell.min_z + 0.07f }, 5.f * storey );
		add_guard( l, { cell.max_x - 0.07f, cell.min_z + 0.09f, cell.max_x - 0.02f, zn - 0.02f }, 5.f * storey );
		add_guard( l, { cell.max_x - 0.07f, zn + 0.02f, cell.max_x - 0.02f, zn + dz - 0.02f }, 4.f * storey );
		l.spawn = { cell.min_x + 0.9f, top + 0.1f, cell.min_z + 0.9f };    // 屋上の角。町を向くと、目の前に、石の載った木箱が見える
		add_first_stones( l, l.spawn.x + 1.55f, top, l.spawn.z + 1.55f );
		l.spawn_yaw = 0.785f;
		l.spawn_pitch = 0.32f;
	}

	// --- 広場の真ん中の赤い塔 ---
	const float item_floor = item_level * storey, top_floor = beam_level * storey;
	{
		const Paint paint = Paint::Center;
		b.add_mass( Builder::around( 0.f, 0.f, 8.f ), 1, paint, brick, { { 0, z, 2.f } } );    // 台。南北に通り抜けられる
		b.roofs.push_back( { Builder::around( 0.f, 0.f, 8.f ), 1, 3, 3 } );
		b.add_solid( Builder::around( 0.f, 0.f, 5.5f ), storey, item_floor, paint );
		b.add_stairs( -5.2f, -8.9f, -8.f, 0, 1, false, 1 );       // 広場から台へ（西）
		b.add_stairs( 0.2f, 8.f, 8.9f, 0, 1, false, -1 );          // 広場から台へ（東）
		b.add_stairs( -5.35f, 5.5f, 6.4f, 1, 3, true, -1 );        // 台から、品物の階へ（北の面。広場から丸見え）

		// 品物の部屋 : 西・東・南に入口、屋根に天窓
		constexpr float t = 0.35f, r = 3.5f, door = 1.f;
		const float y0 = item_floor, y1 = item_floor + door_height, roof_bottom = item_floor + storey - 0.3f, roof_top = item_floor + storey;
		b.add_solid( { -r, r - t, r, r }, y0, roof_bottom, paint );
		auto wall = [&] ( const Rect& a, const Rect& c, const Rect& opening )
		{
			b.add_solid( a, y0, roof_bottom, paint );
			b.add_solid( c, y0, roof_bottom, paint );
			b.add_solid( opening, y1, roof_bottom, paint );
			add_door_frame( l, opening, door_height, y0 );
		};
		wall( { -r, -r, -door, -r + t }, { door, -r, r, -r + t }, { -door, -r, door, -r + t } );
		wall( { -r, -r + t, -r + t, -door }, { -r, door, -r + t, r - t }, { -r, -door, -r + t, door } );
		wall( { r - t, -r + t, r, -door }, { r - t, door, r, r - t }, { r - t, -door, r, door } );
		const Rect hole = { 1.95f, 1.7f, 3.1f, 3.1f };    // てっぺんの縁から離し、いったん屋根に降りられるようにする
		b.add_solid( { -r, -r, r, hole.min_z }, roof_bottom, roof_top, paint );
		b.add_solid( { -r, hole.max_z, r, r }, roof_bottom, roof_top, paint );
		b.add_solid( { -r, hole.min_z, hole.min_x, hole.max_z }, roof_bottom, roof_top, paint );
		b.add_solid( { hole.max_x, hole.min_z, r, hole.max_z }, roof_bottom, roof_top, paint );

		// てっぺん : 細い渡り道の終わり。1 段下りると屋根、その天窓から部屋へ下りられる
		b.add_solid( Builder::around( 0.f, 0.f, 1.1f ), roof_top, top_floor, paint );
		b.add_solid( Builder::around( 0.f, 0.f, 0.28f ), top_floor, 27.f, Paint::Tower );

		add( l, { -1.85f, -0.35f, -1.15f, 0.35f }, 0.9f, Paint::Cover );
		l.blocks.back().bottom = y0;
		l.blocks.back().top = y0 + 0.9f;
		l.blocks.back().blocks_path = false;
		l.item = { -1.5f, y0 + 1.3f, 0.f };
		b.reserve( Builder::around( 0.f, 0.f, 5.5f ), y0, 12.f );

		// 仕掛け
		auto beams = [&] ( const Rect& mark, float floor ) { for ( const float y : { 0.3f, 0.9f, 1.5f, 2.1f } ) { l.trap_marks.push_back( { mark, floor + y, floor + y + 0.05f, Paint::Trap, false, false } ); } };
		l.traps.push_back( { { -door, -r - 0.25f, door, -r + 0.35f }, y0 + 2.4f, "鉄橋の入口のセンサー", y0 - 0.5f } );
		beams( { -door + 0.02f, -r + 0.02f, door - 0.02f, -r + 0.07f }, y0 );
		l.traps.push_back( { { -r + 0.5f, -1.2f, -r + 1.1f, 0.35f }, y0 + 0.25f, "西の入口の床スイッチ", y0 - 0.5f } );    // 北側に寄れば踏まない
		l.trap_marks.push_back( { { -r + 0.5f, -1.2f, -r + 1.1f, 0.35f }, y0, y0 + 0.05f, Paint::Trap, false, false } );
	}

	// --- 高い道 ---
	b.add_bridge( { -0.85f, -28.f + building, 0.85f, -5.5f }, item_floor );    // 南の屋上 → 品物の階の鉄橋
	for ( const float pz : { -19.f, -11.f } ) { for ( const float px : { -0.7f, 0.62f } ) { add_mark( l, { px, pz, px + 0.08f, pz + 0.08f }, 0.f, item_floor - 0.14f, Paint::Iron ); } }

	// 細い渡り道 : 高い塔（16m）→ 赤い塔のてっぺん。当たりは見えない箱、見た目はシーンが作って揺らす
	auto beam = [&] ( const Rect& r )
	{
		l.beams.push_back( { r, top_floor } );
		l.blocks.push_back( { r, top_floor - 0.16f, top_floor, Paint::Doorway, true, false, Skin::Auto, false } );
		b.reserve( { r.min_x - 1.5f, r.min_z - 1.5f, r.max_x + 1.5f, r.max_z + 1.5f }, top_floor );
	};
	constexpr float bw = beam_width * 0.5f;
	beam( { -28.f + building, -bw, -1.1f, bw } );
	beam( { 1.1f, -bw, 28.f - building, bw } );
	beam( { -bw, 1.1f, bw, 28.f - building } );

	// 2・3 階の通路 : 同じ階の屋根や廊下を、路地の上でつなぐ橋
	auto alley = [] ( int cell ) { return Rect{ Builder::center( cell ) + building, 0.f, Builder::center( cell + 1 ) - building, 0.f }; };
	auto bridge_x = [&] ( int i, float at_z, int level ) { const Rect a = alley( i ); b.add_bridge( { a.min_x, at_z - 0.85f, a.max_x, at_z + 0.85f }, level * storey ); };
	auto bridge_z = [&] ( int j, float at_x, int level ) { const Rect a = alley( j ); b.add_bridge( { at_x - 0.85f, a.min_x, at_x + 0.85f, a.max_x }, level * storey ); };
	bridge_x( 1, -44.5f, 1 );    // 南の列の 2 階を、東へ
	bridge_x( 3, -40.5f, 1 );
	bridge_x( 4, -40.5f, 1 );    // 廊下から廊下へ
	bridge_x( 5, -40.5f, 1 );
	bridge_x( 0, -24.5f, 2 );
	bridge_x( 0, -17.f, 2 );
	bridge_z( 1, -31.f, 2 );
	bridge_x( 0, -4.f, 1 );      // 西の塔のふもと
	bridge_x( 5, -4.f, 1 );      // 東の塔のふもと
	bridge_z( 3, -28.2f, 3 );    // 西の塔の中ほど → 北西の屋上
	bridge_x( 0, 17.f, 2 );
	bridge_x( 5, 11.f, 2 );
	bridge_x( 4, 24.95f, 1 );    // 廊下は段ごとに別の位置に開く
	bridge_x( 1, 40.f, 1 );
	bridge_x( 3, 31.5f, 1 );
	bridge_x( 4, 30.7f, 1 );      // 北東の廊下へ
	bridge_x( 5, 30.7f, 1 );
	bridge_x( 1, 44.7f, 1 );      // 北西の廊下へ
	bridge_x( 2, 44.7f, 1 );
	bridge_x( 3, 44.7f, 1 );
	bridge_z( 5, 40.f, 1 );

	// --- 敵が跳び移る道・飛び降りる道 ---
	for ( std::size_t i = 0; i < b.roofs.size(); ++i )
	{
		const Roof& a = b.roofs[ i ];
		for ( std::size_t j = 0; j < b.roofs.size(); ++j )
		{
			const Roof& c = b.roofs[ j ];
			const int drop = a.level - c.level;
			if ( i == j || drop < 0 || drop > 1 || ( drop == 0 && j < i ) || ( a.cell_x == 0 && a.cell_z == 0 ) || ( c.cell_x == 0 && c.cell_z == 0 ) ) { continue; }
			for ( const bool along_x : { true, false } )
			{
				const float gap = along_x ? c.rect.min_x - a.rect.max_x : c.rect.min_z - a.rect.max_z, back = along_x ? a.rect.min_x - c.rect.max_x : a.rect.min_z - c.rect.max_z;
				const bool is_forward = gap > 2.f && gap < 3.f;
				if ( ! is_forward && ! ( back > 2.f && back < 3.f ) ) { continue; }
				const float low = along_x ? ( std::max )( a.rect.min_z, c.rect.min_z ) : ( std::max )( a.rect.min_x, c.rect.min_x ), high = along_x ? ( std::min )( a.rect.max_z, c.rect.max_z ) : ( std::min )( a.rect.max_x, c.rect.max_x );
				if ( high - low < 2.f ) { continue; }

				const float ea = along_x ? ( is_forward ? a.rect.max_x - 0.8f : a.rect.min_x + 0.8f ) : ( is_forward ? a.rect.max_z - 0.8f : a.rect.min_z + 0.8f );
				const float ec = along_x ? ( is_forward ? c.rect.min_x + 0.8f : c.rect.max_x - 0.8f ) : ( is_forward ? c.rect.min_z + 0.8f : c.rect.max_z - 0.8f );
				for ( const float k : { 0.5f, 0.3f, 0.7f, 0.15f, 0.85f } )
				{
					const float s = low + ( high - low ) * k, ya = a.level * storey, yc = c.level * storey;
					const Point from = along_x ? Point{ ea, ya, s } : Point{ s, ya, ea }, to = along_x ? Point{ ec, yc, s } : Point{ s, yc, ec };
					const bool is_near_bridge = std::any_of( b.bridged.begin(), b.bridged.end(), [&] ( const auto& q ) { return std::abs( q[ 2 ] - ya ) < 0.1f && drop == 0 && std::hypot( q[ 0 ] - ( from.x + to.x ) * 0.5f, q[ 1 ] - ( from.z + to.z ) * 0.5f ) < 6.f; } );
					if ( is_near_bridge ) { break; }
					if ( ! b.is_clear( Builder::around( from.x, from.z, 0.6f ), ya, ya + 2.f ) || ! b.is_clear( Builder::around( to.x, to.z, 0.6f ), yc, yc + 2.f ) || ! b.is_arc_free( from, to ) || ( drop == 0 && ! b.is_arc_free( to, from ) ) ) { continue; }
					l.climbs.push_back( { to, from, drop == 0 ? Climb::Kind::Jump : Climb::Kind::Drop } );
					b.reserve( Builder::around( from.x, from.z, 0.7f ), ya );
					b.reserve( Builder::around( to.x, to.z, 0.7f ), yc );
					break;
				}
			}
		}

		// 屋根 → 地面
		if ( a.level > 2 || ( a.cell_x == 0 && a.cell_z == 0 ) ) { continue; }
		const float mx = ( a.rect.min_x + a.rect.max_x ) * 0.5f, mz = ( a.rect.min_z + a.rect.max_z ) * 0.5f, y = a.level * storey;
		const std::pair< Point, Point > ways[] = {
			{ { a.rect.max_x - 0.7f, y, mz }, { a.rect.max_x + 1.25f, 0.f, mz } }, { { a.rect.min_x + 0.7f, y, mz }, { a.rect.min_x - 1.25f, 0.f, mz } },
			{ { mx, y, a.rect.max_z - 0.7f }, { mx, 0.f, a.rect.max_z + 1.25f } }, { { mx, y, a.rect.min_z + 0.7f }, { mx, 0.f, a.rect.min_z - 1.25f } } };
		for ( const auto& [ from, to ] : ways )
		{
			if ( std::abs( to.x ) > half - 0.7f || std::abs( to.z ) > half - 0.7f ) { continue; }
			if ( ! b.is_clear( Builder::around( from.x, from.z, 0.6f ), y, y + 2.f ) || ! b.is_clear( Builder::around( to.x, to.z, 0.6f ), 0.05f, 2.f ) || ! b.is_arc_free( from, to ) ) { continue; }
			l.climbs.push_back( { to, from, Climb::Kind::Drop } );
			b.reserve( Builder::around( from.x, from.z, 0.7f ), y );
			b.reserve( Builder::around( to.x, to.z, 0.7f ), 0.f );
			break;
		}
	}

	// --- 敵。路地と広場の 6 体、塔を回る 1 体、屋根の見張り 3 体、門番 11 体。銃を撃つ物と撃たない物を、隣り合う区画で交互に置く ---
	auto loop = [&] ( RobotKind kind, std::vector< Point > points )
	{
		for ( const auto& p : points ) { b.reserve( Builder::around( p.x, p.z, 1.f ), p.y ); }
		EnemyPlan plan{ std::move( points ) };
		plan.kind = kind;
		l.enemies.push_back( std::move( plan ) );
	};
	loop( RobotKind::Gunner, { { 10.2f, 0.f, -10.2f }, { 10.2f, 0.f, 10.2f }, { -10.2f, 0.f, 10.2f }, { -10.2f, 0.f, -10.2f } } );                                   // 広場
	loop( RobotKind::Catcher, { { -35.f, 0.f, -35.f }, { -7.f, 0.f, -35.f }, { -7.f, 0.f, -21.f }, { -35.f, 0.f, -21.f } } );                                      // 南西
	loop( RobotKind::Gunner, { { 35.f, 0.f, -21.f }, { 7.f, 0.f, -21.f }, { 7.f, 0.f, -35.f }, { 35.f, 0.f, -35.f } } );                                          // 南東
	loop( RobotKind::Catcher, { { 7.f, 0.f, 35.f }, { 7.f, 0.f, 21.f }, { 35.f, 0.f, 21.f }, { 35.f, 0.f, 35.f } } );                                              // 北東（北の門の前）
	loop( RobotKind::Gunner, { { -35.f, 0.f, 21.f }, { -7.f, 0.f, 21.f }, { -7.f, 0.f, 35.f }, { -35.f, 0.f, 35.f } } );                                          // 北西（西の門の前）
	loop( RobotKind::Catcher, { { 35.f, 0.f, 7.f }, { 21.f, 0.f, 7.f }, { 21.f, 0.f, -7.f }, { 35.f, 0.f, -7.f } } );                                              // 東の塔のまわり
	loop( RobotKind::Catcher, { { 4.5f, item_floor, -4.5f }, { 4.5f, item_floor, 4.5f }, { -4.5f, item_floor, 4.5f }, { -4.5f, item_floor, -4.5f }, { -4.5f, item_floor, 4.5f }, { 4.5f, item_floor, 4.5f } } );    // 品物の部屋の東・北・西を行き来する（南は、鉄橋の門番の持ち場）

	auto sentry = [&] ( const Rect& area, std::vector< Post > posts )
	{
		// 持ち場から次の持ち場へはまっすぐ歩くので、間にも物を置かない
		for ( std::size_t i = 0; i < posts.size(); ++i )
		{
			const Point &p = posts[ i ].position, &q = posts[ ( i + 1 ) % posts.size() ].position;
			b.reserve( { ( std::min )( p.x, q.x ) - 0.8f, ( std::min )( p.z, q.z ) - 0.8f, ( std::max )( p.x, q.x ) + 0.8f, ( std::max )( p.z, q.z ) + 0.8f }, p.y );
		}
		l.enemies.push_back( { {}, area, std::move( posts ) } );
	};
	{
		const Rect s = b.roof( 3, 1, 3 ).rect;    // 鉄橋のたもと : 橋を見る時間と、西の屋根を見る時間
		sentry( { s.min_x + 0.6f, s.min_z + 0.6f, s.max_x - 0.6f, s.max_z - 0.6f }, { { { 2.5f, item_floor, s.max_z - 1.2f }, 0.f, 6.f }, { { -4.5f, item_floor, s.max_z - 1.5f }, -1.57f, 6.f } } );
		const Rect w = b.roof( 1, 4, 3 ).rect;    // 北西の屋上 : 広場の西側と、西の塔
		sentry( { w.min_x + 0.6f, w.min_z + 0.6f, w.max_x - 0.6f, w.max_z - 0.6f }, { { { w.max_x - 1.1f, item_floor, w.min_z + 3.f }, 1.57f, 6.f }, { { w.min_x + 1.1f, item_floor, w.min_z + 3.f }, 3.14f, 5.f } } );
		const Rect e = b.roof( 5, 4, 2 ).rect;    // 東の屋根 : 広場の東側と、北の路地
		sentry( { e.min_x + 0.6f, e.min_z + 0.6f, e.max_x - 0.6f, e.max_z - 0.6f }, { { { e.min_x + 1.1f, 2.f * storey, e.min_z + 2.f }, -1.9f, 6.f }, { { e.min_x + 1.1f, 2.f * storey, e.max_z - 1.1f }, -0.4f, 5.f } } );
	}

	// 門番 : 何があっても持ち場を離れない。鉄の台に立つ。通り方は、立つ所で変わる
	//   向きを変えず、近づく道をすべて見ている : 空き缶・石・鐘などの音で目をそらさせ、その間に脇を抜ける。ほかの道は残っている
	//   向きを変える                           : 見ていない間に通る
	//   向きを変えず、片側だけを見ている       : 背中へ回り込む
	auto guard = [&] ( const Point& p, std::vector< std::pair< float, float > > looks, float view_half_angle = 0.7854f )
	{
		EnemyPlan plan;
		plan.kind = RobotKind::Gatekeeper;
		plan.area = Builder::around( p.x, p.z, 0.6f );
		plan.view_half_angle = view_half_angle;
		for ( const auto& [ yaw, stay ] : looks ) { plan.posts.push_back( { p, yaw, stay } ); }
		b.reserve( Builder::around( p.x, p.z, 1.1f ), p.y );
		add_mark( l, Builder::around( p.x, p.z, 0.55f ), p.y, p.y + 0.035f, Paint::Iron );
		l.enemies.push_back( std::move( plan ) );
	};
	//
	// 品物へ : 広い道（外階段・鉄橋）には門番がいる。細い渡り道だけは、門番がいない代わりに、落ちると助からない
	guard( { -7.42f, storey, 7.42f }, { { 2.356f, 5.f } }, 1.1f );         // 外階段の口。台の角に立ち、西と北の両方の通り道を見続ける。背中は、北西の屋根から狙える
	guard( { -2.7f, item_floor, -4.5f }, { { 2.8f, 5.f } }, 1.25f );      // 鉄橋の渡り終わり
	// 外へ : 3 つの門のどれにも門番がいる。両脇の壁で、必ず前を通る
	guard( { 49.45f, 0.f, -21.f }, { { -1.5708f, 5.f } }, 1.31f );
	guard( { -49.45f, 0.f, 21.f }, { { 1.5708f, 5.f } }, 1.31f );
	guard( { 7.f, 0.f, 49.45f }, { { 3.1416f, 5.f } }, 1.31f );
	for ( const float side : { -2.3f, 2.3f } )
	{
		add( l, { 48.95f, -21.f + side - 0.15f, half, -21.f + side + 0.15f }, 3.2f, Paint::OuterWall );
		add( l, { -half, 21.f + side - 0.15f, -48.95f, 21.f + side + 0.15f }, 3.2f, Paint::OuterWall );
		add( l, { 7.f + side - 0.15f, 48.95f, 7.f + side + 0.15f, half }, 3.2f, Paint::OuterWall );
	}
	// 町と広場の間の路地 : 幅いっぱいを見張る
	guard( { -21.f, 0.f, -25.f }, { { 3.1416f, 5.f } }, 1.1f );            // 南西。開始の塔から広場へ、いちばん近い道
	guard( { -28.f, 0.f, 7.f }, { { -1.5708f, 5.f } }, 1.1f );             // 西
	guard( { 21.f, 0.f, -28.f }, { { 3.1416f, 5.f } }, 1.1f );             // 南東
	guard( { 21.f, 0.f, 28.f }, { { 3.1416f, 5.f } }, 1.1f );              // 北東。広場から北の門と東へ
	guard( { 2.f, 0.f, 0.f }, { { 3.1416f, 5.f } } );                      // 塔の台の下の通り道。南だけを見続ける
	guard( { -21.f, 0.f, -7.f }, { { 0.f, 4.f }, { 1.5708f, 4.f }, { 3.1416f, 4.f }, { -1.5708f, 4.f } } );        // 西の四つ辻。4 つの路地を順に見る

	// --- 鐘 : 空き缶か石を当てると、遠くの敵まで引き寄せる。高い壁から腕木でつる ---
	auto bell = [&] ( float wall_x, float wall_z, float y, float dx, float dz )
	{
		const float px = wall_x + dx * 0.75f, pz = wall_z + dz * 0.75f, half_x = std::abs( dx ) > 0.f ? 0.45f : 0.04f, half_z = std::abs( dz ) > 0.f ? 0.45f : 0.04f;
		l.blocks.push_back( { { wall_x + dx * 0.45f - half_x + 0.f, wall_z + dz * 0.45f - half_z, wall_x + dx * 0.45f + half_x, wall_z + dz * 0.45f + half_z }, y, y + 0.08f, Paint::Iron, false, false } );
		l.bells.push_back( { { px, y, pz }, 1.f, 2.6f, std::abs( dx ) > 0.f ? 0.f : 1.5708f } );
		b.reserve( Builder::around( px, pz, 0.7f ), 2.f, y - 1.7f );    // 下から見上げる所にも、洗濯物などを置かない
	};
	bell( -28.f + building, 3.f, 5.2f, 1.f, 0.f );       // 西の塔の、広場側の壁（赤い塔の門番を引き離せる）
	bell( 42.f - building, -10.5f, 5.2f, -1.f, 0.f );    // 東の門の手前の路地
	bell( 3.f, 28.f - building, 5.6f, 0.f, -1.f );       // 北の塔の、広場側の壁
	bell( -28.f - building, -28.f, 4.6f, -1.f, 0.f );    // 南西の路地
	bell( -42.f + building, 17.f, 2.9f, 1.f, 0.f );      // 西の門の手前の路地
	bell( 14.f - building, 37.f, 2.9f, -1.f, 0.f );      // 北の門の手前の路地

	// 赤い塔のてっぺんの大きな鐘 : 広場の屋根の見張りが、そろって塔の上を向く。広場の巡回と塔の門番にも聞こえる
	{
		constexpr float y = top_floor + 2.7f;
		l.blocks.push_back( { { -0.06f, -1.5f, 0.06f, -0.26f }, y, y + 0.12f, Paint::Iron, false, false } );
		l.bells.push_back( { { 0.f, y, -1.1f }, 1.8f, 3.65f, 1.5708f, true } );
	}

	// --- 滑車 : 高い所から、遠くの屋根へ一気に滑り降りる。滑る音は聞こえる ---
	auto zipline = [&] ( const Point& from, const Point& to )
	{
		constexpr float hang = 2.05f, hop = 0.45f;    // RideComponent と同じ
		l.ziplines.push_back( { { from.x, from.y + hang + hop, from.z }, { to.x, to.y + hang, to.z } } );
		constexpr int parts = 60;    // 滑る人が通る所には、何も置かない
		for ( int n = 0; n <= parts; ++n )
		{
			const float t = static_cast< float >( n ) / parts;
			b.reserve( Builder::around( from.x + ( to.x - from.x ) * t, from.z + ( to.z - from.z ) * t, 0.8f ), from.y + hop + ( to.y - from.y - hop ) * t - 0.4f );
		}
		for ( const bool is_start : { true, false } )
		{
			const Point& p = is_start ? from : to;
			const float height = is_start ? hang + hop : hang;
			// 柱は、通り道の脇に 2 本
			const float dx = to.x - from.x, dz = to.z - from.z, length = std::hypot( dx, dz ), sx = -dz / length * 0.62f, sz = dx / length * 0.62f;
			for ( const float side : { -1.f, 1.f } ) { l.blocks.push_back( { Builder::around( p.x + sx * side, p.z + sz * side, 0.04f ), p.y, p.y + height + 0.12f, Paint::Iron, false, false } ); }
			l.rails.push_back( { { p.x - sx, p.y + height + 0.09f, p.z - sz }, { p.x + sx, p.y + height + 0.09f, p.z + sz }, 0.06f, 0.06f, 0.05f } );
			b.reserve( Builder::around( p.x, p.z, 1.1f ), p.y );
		}
	};
	zipline( { -42.7f, 6.f * storey, -45.3f }, { 16.5f, item_floor, -42.6f } );     // 開始の塔 → 南の列の 3 階。町へ入る、いちばん速い道
	zipline( { 5.05f, item_floor, 5.05f }, { 25.2f, 2.f * storey, 24.6f } );        // 赤い塔の品物の階 → 北東の屋根。盗んだ後の、大胆な逃げ道
	zipline( { -4.6f, top_floor, 24.f }, { -25.6f, item_floor, 25.f } );            // 北の塔 → 北西の屋上（西の門の側へ）
	zipline( { 24.f, top_floor, -4.95f }, { 14.f, 2.f * storey, -30.6f } );          // 東の塔 → 南の屋根

	// --- 音の響く鉄板。近道の路地に敷く ---
	auto noisy = [&] ( const Rect& r )
	{
		l.noisy_floors.push_back( r );
		b.reserve( r, 0.f, 0.3f );
		l.blocks.push_back( { { r.min_x + 0.045f, r.min_z + 0.045f, r.max_x - 0.045f, r.max_z - 0.045f }, 0.f, 0.04f, Paint::Cover, false, false, Skin::Tin } );
	};
	noisy( { -22.25f, -30.f, -19.75f, -28.2f } );
	noisy( { 5.75f, -29.f, 8.25f, -27.f } );
	noisy( { 19.75f, -44.f, 22.25f, -42.f } );
	noisy( { 5.75f, 39.f, 8.25f, 41.f } );
	noisy( { -36.25f, 12.f, -33.75f, 14.f } );
	noisy( { 33.75f, -3.f, 36.25f, -1.f } );
	noisy( { 1.f, -7.9f, 3.f, -6.f } );      // 塔の下の通り道

	// --- 隠れ場所 ---
	auto part = [&] ( const Rect& r, float bottom, float top, bool is_solid, bool blocks_path, Skin skin ) { l.blocks.push_back( { r, bottom, top, Paint::Hideout, is_solid, blocks_path && bottom < 0.5f, skin } ); };
	std::vector< std::pair< std::size_t, std::size_t > > hideout_blocks;    // 隠れ場所ごとの、箱の範囲（置き換えるときに使う）
	auto place = [&] ( HideoutKind kind, const Rect& r, const Point& exit, float y )
	{
		const std::size_t first_block = l.blocks.size();
		const float cx = ( r.min_x + r.max_x ) * 0.5f, cz = ( r.min_z + r.max_z ) * 0.5f;
		const bool along_x = r.max_x - r.min_x > r.max_z - r.min_z;
		Hideout h{ "", r, false, exit, exit };
		h.kind = kind;
		h.floor = y;
		switch ( kind )
		{
		case HideoutKind::Bin:
			part( { r.min_x + 0.03f, r.min_z + 0.03f, r.max_x - 0.03f, r.max_z - 0.03f }, y, y + 1.2f, true, true, Skin::Bin );
			part( r, y + 1.2f, y + 1.32f, true, false, Skin::Tin );
			part( { cx - 0.18f, cz - 0.05f, cx + 0.18f, cz + 0.05f }, y + 1.3f, y + 1.39f, false, false, Skin::Metal );
			h.name = "ゴミ箱"; h.eye_height = 1.05f; h.has_lid = true;
			break;

		case HideoutKind::Boxes:
			for ( int i = 0; i < 3; ++i )
			{
				auto piece = [&] ( float from, float to, float inset, float bottom, float top )
				{
					const Rect q = along_x ? Rect{ r.min_x + ( r.max_x - r.min_x ) * from + 0.01f, r.min_z + inset, r.min_x + ( r.max_x - r.min_x ) * to - 0.01f, r.max_z - inset * 0.7f } : Rect{ r.min_x + inset, r.min_z + ( r.max_z - r.min_z ) * from + 0.01f, r.max_x - inset * 0.7f, r.min_z + ( r.max_z - r.min_z ) * to - 0.01f };
					part( q, bottom, top, false, bottom < 0.1f, Skin::Cardboard );
				};
				piece( i / 3.f, ( i + 1 ) / 3.f, 0.02f + 0.02f * i, y, y + 0.7f - 0.04f * i );
				piece( i / 3.f + 0.04f, ( i + 1 ) / 3.f - 0.02f, 0.06f + 0.03f * i, y + 0.69f - 0.04f * i, y + 1.15f + ( i == 1 ? 0.2f : -0.1f * i ) );
			}
			h.name = "段ボールの束"; h.is_soft = true; h.inside = { cx, y + 0.05f, cz };
			break;

		case HideoutKind::Tin:
		{
			// 壁の前に立てた板 2 枚と、片方の脇の板。板の間と、開いている脇から外が見える。中から見るのも、この板そのもの
			const float ox = exit.x - cx, oz = exit.z - cz;
			auto sheet = [&] ( float from, float to, float depth, float top )
			{
				if ( std::abs( ox ) > std::abs( oz ) ) { const float px = ox > 0.f ? r.max_x - depth : r.min_x + depth - 0.06f; part( { px, r.min_z + ( r.max_z - r.min_z ) * from, px + 0.06f, r.min_z + ( r.max_z - r.min_z ) * to }, y, y + top, true, true, Skin::Tin ); }
				else                                   { const float pz = oz > 0.f ? r.max_z - depth : r.min_z + depth - 0.06f; part( { r.min_x + ( r.max_x - r.min_x ) * from, pz, r.min_x + ( r.max_x - r.min_x ) * to, pz + 0.06f }, y, y + top, true, true, Skin::Tin ); }
			};
			sheet( 0.f, 0.46f, 0.06f, 1.9f );
			sheet( 0.54f, 1.f, 0.14f, 2.1f );
			const float gap = 0.36f;    // 脇の板と、前の板の間
			if ( std::abs( ox ) > std::abs( oz ) ) { part( { r.min_x + ( ox > 0.f ? 0.03f : gap ), r.min_z, r.max_x - ( ox > 0.f ? gap : 0.03f ), r.min_z + 0.05f }, y, y + 1.8f, true, true, Skin::Tin ); }
			else                                   { part( { r.min_x, r.min_z + ( oz > 0.f ? 0.03f : gap ), r.min_x + 0.05f, r.max_z - ( oz > 0.f ? gap : 0.03f ) }, y, y + 1.8f, true, true, Skin::Tin ); }
			h.name = "トタン板の陰"; h.eye_height = 1.4f; h.inside = { cx, y + 0.05f, cz };
			break;
		}

		case HideoutKind::Car:
		{
			auto put = [&] ( float a0, float b0, float a1, float b1, float bottom, float top, bool is_solid, bool blocks, Skin skin ) { part( along_x ? Rect{ cx + a0, cz + b0, cx + a1, cz + b1 } : Rect{ cx + b0, cz + a0, cx + b1, cz + a1 }, y + bottom, y + top, is_solid, blocks, skin ); };
			put( -1.3f, -0.5f, 1.3f, 0.5f, 0.15f, 0.8f, true, true, Skin::Car );
			put( -0.8f, -0.4f, 0.7f, 0.4f, 0.78f, 1.3f, true, false, Skin::Glass );
			put( -0.84f, -0.44f, 0.74f, 0.44f, 1.3f, 1.36f, true, false, Skin::Metal );
			for ( const float a : { -0.91f, 0.91f } ) { put( a - 0.2f, -0.47f, a + 0.2f, 0.53f, 0.f, 0.4f, false, false, Skin::Rubber ); }
			for ( const float a : { -1.3f, 1.3f } )
			{
				put( a - 0.06f, -0.47f, a + 0.06f, 0.47f, 0.2f, 0.36f, false, false, Skin::Metal );
				put( a - 0.015f, -0.43f, a + 0.015f, 0.43f, 0.40f, 0.75f, false, false, Skin::Tin );
				for ( const float side : { -0.3f, 0.3f } ) { put( a - 0.03f, side - 0.1f, a + 0.03f, side + 0.1f, 0.46f, 0.62f, false, false, Skin::Lamp ); }
			}
			h.name = "壊れた車";
			break;
		}
		}
		l.hideouts.push_back( h );
		hideout_blocks.push_back( { first_block, l.blocks.size() } );
		b.reserve( { r.min_x - 0.1f, r.min_z - 0.1f, r.max_x + 0.1f, r.max_z + 0.1f }, y );
		b.reserve( Builder::around( exit.x, exit.z, 0.5f ), y );
	};

	/// 建物の外側の面に、奥行き depth・幅 width の物を付けて置く所を探す。向かいとの間は、敵が通れる幅を残す
	struct Spot { Rect rect; Point exit; Side side; };
	auto find_spot = [&] ( const Rect& wall, float width, float depth, float y, float height, float passage ) -> std::optional< Spot >
	{
		const int first = static_cast< int >( b.random( 0.f, 3.99f ) );
		for ( int n = 0; n < 4; ++n )
		{
			const Side side = static_cast< Side >( ( first + n ) % 4 );
			const bool is_x = side == Side::North || side == Side::South;    // 面が x に沿う
			const float low = ( is_x ? wall.min_x : wall.min_z ) + 0.3f, high = ( is_x ? wall.max_x : wall.max_z ) - 0.3f - width;
			for ( int trial = 0; trial < 5 && high > low; ++trial )
			{
				const float s = b.random( low, high ), out = depth + passage;
				auto make = [&] ( float d0, float d1, float beside = 0.f )
				{
					if ( side == Side::North ) { return Rect{ s - beside, wall.max_z + d0, s + width + beside, wall.max_z + d1 }; }
					if ( side == Side::South ) { return Rect{ s - beside, wall.min_z - d1, s + width + beside, wall.min_z - d0 }; }
					if ( side == Side::East )  { return Rect{ wall.max_x + d0, s - beside, wall.max_x + d1, s + width + beside }; }
					return Rect{ wall.min_x - d1, s - beside, wall.min_x - d0, s + width + beside };
				};
				const Rect r = make( 0.f, depth ), whole = make( 0.02f, out ), wide = make( 0.02f, out, y < 0.01f ? 1.3f : 0.f );    // 向かいの物と斜めに並んで、道を詰まらせないよう、両脇も空ける
				if ( whole.min_x < -half || whole.min_z < -half || whole.max_x > half || whole.max_z > half ) { continue; }
				if ( ! b.is_clear( { r.min_x + ( side == Side::East ? 0.02f : 0.f ), r.min_z + ( side == Side::North ? 0.02f : 0.f ), r.max_x - ( side == Side::West ? 0.02f : 0.f ), r.max_z - ( side == Side::South ? 0.02f : 0.f ) }, y + 0.05f, y + height ) || ! b.is_clear( wide, y + 0.05f, y + height, false ) || ! b.has_floor( whole, y ) ) { continue; }
				const Rect e = make( depth + 0.55f, depth + 0.55f );
				return Spot{ r, { ( e.min_x + e.max_x ) * 0.5f, y + 0.05f, ( e.min_z + e.max_z ) * 0.5f }, side };
			}
		}
		return std::nullopt;
	};

	// 地面 : どの建物にも 1 つ。種類は順に替える
	std::size_t kinds = 0;
	for ( const auto& roof : std::vector< Roof >( b.roofs ) )
	{
		if ( roof.cell_x == 3 && roof.cell_z == 3 ) { continue; }
		const bool is_kiosk = ( roof.cell_x == 2 || roof.cell_x == 4 ) && ( roof.cell_z == 2 || roof.cell_z == 4 );
		if ( ! is_kiosk && std::any_of( l.hideouts.begin(), l.hideouts.end(), [&] ( const Hideout& h ) { return Builder::overlaps( h.rect, Builder::cell_rect( roof.cell_x, roof.cell_z ), 1.1f ); } ) ) { continue; }
		constexpr HideoutKind order[] = { HideoutKind::Bin, HideoutKind::Boxes, HideoutKind::Tin, HideoutKind::Bin, HideoutKind::Boxes, HideoutKind::Car };
		constexpr float widths[] = { 1.f, 2.6f, 1.05f, 2.6f }, depths[] = { 1.f, 1.f, 1.f, 1.f };
		HideoutKind kind = order[ kinds % 6 ];
		// enum の順 : Bin, Car, Tin, Boxes
		const std::size_t n = kind == HideoutKind::Bin ? 0 : kind == HideoutKind::Boxes ? 1 : kind == HideoutKind::Tin ? 2 : 3;
		auto spot = find_spot( roof.rect, widths[ n ], depths[ n ], 0.f, 2.2f, 1.45f );
		if ( ! spot ) { kind = HideoutKind::Bin; spot = find_spot( roof.rect, 1.f, 1.f, 0.f, 1.5f, 1.45f ); }
		if ( ! spot ) { continue; }
		place( kind, spot->rect, spot->exit, 0.f );
		++kinds;
	}

	// 塔の台の下の通り道から : 北へ出たすぐの所
	for ( int n = 0; n < 40; ++n )
	{
		const auto spot = find_spot( Builder::around( 0.f, 0.f, 8.f ), 1.f, 1.f, 0.f, 1.5f, 1.45f );
		if ( ! spot || spot->side != Side::North ) { continue; }
		place( HideoutKind::Bin, spot->rect, spot->exit, 0.f );
		break;
	}

	// 足りない所を補う : 路地の辻と外周のどこからでも、2 つ以上選べるようにする。外周では、外壁に付けても置く
	{
		std::vector< Rect > walls;
		for ( const auto& roof : b.roofs ) { walls.push_back( roof.rect ); }
		walls.push_back( Builder::cell_rect( 0, 0 ) );
		for ( float a = -half; a < half; a += 10.f )
		{
			walls.push_back( { a, w0, a + 10.f, w1 } );
			walls.push_back( { a, -w1, a + 10.f, -w0 } );
			walls.push_back( { w0, a, w1, a + 10.f } );
			walls.push_back( { -w1, a, -w0, a + 10.f } );
		}
		const float lines[] = { -48.8f, -45.f, -42.f, -35.f, -28.f, -21.f, -14.f, -7.f, 0.f, 7.f, 14.f, 21.f, 28.f, 35.f, 42.f, 45.f, 48.8f };
		for ( const float px : lines )
		{
			for ( const float pz : lines )
			{
				if ( ! b.is_clear( Builder::around( px, pz, 0.2f ), 2.3f, 2.9f, false ) ) { continue; }
				const float reach = std::abs( px ) > 40.f || std::abs( pz ) > 40.f ? 13.f : 14.5f;    // 外周は、建物を回り込む道が長い
				auto away = [&] ( const Point& p ) { return std::abs( p.x - px ) + std::abs( p.z - pz ); };
				auto count = [&] { return std::count_if( l.hideouts.begin(), l.hideouts.end(), [&] ( const Hideout& h ) { return h.floor < 1.f && away( h.exit ) < reach; } ); };
				for ( std::size_t n = 0; n < walls.size() * 8 && count() < 2; ++n )
				{
					const Rect& w = walls[ n % walls.size() ];
					if ( ! w.contains( px, pz, 9.f ) ) { continue; }
					const bool is_soft = kinds % 3 == 1;
					const auto spot = find_spot( w, is_soft ? 2.6f : 1.f, 1.f, 0.f, 1.5f, 1.2f );
					if ( ! spot || away( spot->exit ) >= reach ) { continue; }
					place( is_soft ? HideoutKind::Boxes : HideoutKind::Bin, spot->rect, spot->exit, 0.f );
					++kinds;
				}
			}
		}
	}

	// 屋根の上 : 段のある建物の、低い方の屋根の壁ぎわ
	int roof_hideouts = 0;
	for ( const auto& roof : std::vector< Roof >( b.roofs ) )
	{
		if ( roof.level < 2 || roof.level > 3 ) { continue; }
		for ( const auto& low : std::vector< Roof >( b.roofs ) )
		{
			if ( low.level >= roof.level || low.level < 1 || low.cell_x != roof.cell_x || low.cell_z != roof.cell_z || ( low.cell_x == 0 && low.cell_z == 0 ) ) { continue; }
			const bool is_tin = roof_hideouts % 2 == 0;
			if ( const auto spot = find_spot( roof.rect, 1.05f, 1.f, low.level * storey, 2.2f, 1.f ) ) { place( is_tin ? HideoutKind::Tin : HideoutKind::Boxes, spot->rect, spot->exit, low.level * storey ); ++roof_hideouts; break; }
		}
	}

	// 半分を、中に入れない障害物に置き換える。陰にはなるが、回り込まれると見つかる。
	// 隠れ場所の混んでいる所から選び、どの路地からも、少し歩けば 2 つ以上選べるように残す
	{
		std::vector< Point > places;    // 路地の辻と外周の、歩ける所
		const float lines[] = { -48.8f, -45.f, -42.f, -35.f, -28.f, -21.f, -14.f, -7.f, 0.f, 7.f, 14.f, 21.f, 28.f, 35.f, 42.f, 45.f, 48.8f };
		for ( const float px : lines ) { for ( const float pz : lines ) { if ( b.is_clear( Builder::around( px, pz, 0.2f ), 2.3f, 2.9f, false ) ) { places.push_back( { px, 0.f, pz } ); } } }

		const std::size_t all = l.hideouts.size();
		std::vector< bool > is_kept( all, true );
		auto away = [&] ( const Point& p, const Point& q ) { return std::abs( p.x - q.x ) + std::abs( p.z - q.z ); };
		auto can_remove = [&] ( std::size_t n )
		{
			if ( l.hideouts[ n ].floor > 1.f ) { return true; }
			constexpr float reach = 22.f;
			for ( const auto& p : places )
			{
				if ( away( p, l.hideouts[ n ].exit ) >= reach ) { continue; }
				int count = 0;
				for ( std::size_t m = 0; m < all; ++m ) { if ( m != n && is_kept[ m ] && l.hideouts[ m ].floor < 1.f && away( p, l.hideouts[ m ].exit ) < reach ) { ++count; } }
				if ( count < 2 ) { return false; }
			}
			return true;
		};
		auto is_roof = [&] ( std::size_t n ) { return l.hideouts[ n ].floor > 1.f; };
		const std::size_t roofs = static_cast< std::size_t >( std::count_if( l.hideouts.begin(), l.hideouts.end(), [] ( const Hideout& h ) { return h.floor > 1.f; } ) );
		for ( std::size_t removed = 0; removed < all / 2; ++removed )
		{
			const bool takes_roof = removed < roofs / 2;    // 屋根の上も、地面も、それぞれ半分ずつ
			std::optional< std::size_t > best;
			float best_distance = 1e9f;
			for ( std::size_t n = 0; n < all; ++n )
			{
				if ( ! is_kept[ n ] || is_roof( n ) != takes_roof ) { continue; }
				float nearest = 1e9f;
				for ( std::size_t m = 0; m < all; ++m ) { if ( m != n && is_kept[ m ] && std::abs( l.hideouts[ m ].floor - l.hideouts[ n ].floor ) < 1.f ) { nearest = ( std::min )( nearest, away( l.hideouts[ m ].exit, l.hideouts[ n ].exit ) ); } }
				if ( nearest < best_distance && can_remove( n ) ) { best = n; best_distance = nearest; }
			}
			if ( ! best ) { break; }
			is_kept[ * best ] = false;
		}

		const std::vector< Hideout > hideouts = l.hideouts;
		l.hideouts.clear();
		for ( std::size_t n = 0; n < all; ++n ) { if ( is_kept[ n ] ) { l.hideouts.push_back( hideouts[ n ] ); } }
		for ( std::size_t n = all; n-- > 0; ) { if ( ! is_kept[ n ] ) { l.blocks.erase( l.blocks.begin() + static_cast< std::ptrdiff_t >( hideout_blocks[ n ].first ), l.blocks.begin() + static_cast< std::ptrdiff_t >( hideout_blocks[ n ].second ) ); } }

		int kind = 0;
		for ( std::size_t n = 0; n < all; ++n )
		{
			if ( is_kept[ n ] ) { continue; }
			const Rect& r = hideouts[ n ].rect;
			const float y = hideouts[ n ].floor;
			const bool along_x = r.max_x - r.min_x > r.max_z - r.min_z, is_long = ( std::max )( r.max_x - r.min_x, r.max_z - r.min_z ) > 2.f;
			auto put = [&] ( float a0, float b0, float a1, float b1, float bottom, float top, Skin skin, Paint paint = Paint::Cover )    // 長い方・短い方を、それぞれ 0〜1 で
			{
				const float w = r.max_x - r.min_x, d = r.max_z - r.min_z;
				const Rect q = along_x ? Rect{ r.min_x + w * a0, r.min_z + d * b0, r.min_x + w * a1, r.min_z + d * b1 } : Rect{ r.min_x + w * b0, r.min_z + d * a0, r.min_x + w * b1, r.min_z + d * a1 };
				l.blocks.push_back( { q, y + bottom, y + top, paint, true, bottom < 0.05f && y < 0.01f, skin } );
				l.obstacles.push_back( { q, y + bottom, y + top, Paint::Cover } );
			};
			switch ( y > 1.f ? 3 : kind++ % 3 )    // 室外機の山は、屋根の上だけ
			{
			case 0:    // 積んだ木箱
				if ( is_long ) { put( 0.02f, 0.04f, 0.36f, 0.94f, 0.f, 0.86f, Skin::Auto ); put( 0.38f, 0.08f, 0.70f, 0.90f, 0.f, 0.78f, Skin::Auto ); put( 0.73f, 0.04f, 0.98f, 0.72f, 0.f, 0.62f, Skin::Auto ); put( 0.12f, 0.12f, 0.44f, 0.84f, 0.86f, 1.52f, Skin::Auto ); }
				else           { put( 0.04f, 0.04f, 0.94f, 0.94f, 0.f, 0.84f, Skin::Auto ); put( 0.14f, 0.12f, 0.80f, 0.78f, 0.84f, 1.42f, Skin::Auto ); }
				break;
			case 1:    // コンクリートの塊
				if ( is_long ) { put( 0.02f, 0.10f, 0.49f, 0.70f, 0.f, 1.05f, Skin::Block ); put( 0.51f, 0.16f, 0.98f, 0.76f, 0.f, 1.05f, Skin::Block ); }
				else           { put( 0.03f, 0.05f, 0.95f, 0.60f, 0.f, 1.05f, Skin::Block ); put( 0.10f, 0.62f, 0.78f, 0.95f, 0.f, 0.48f, Skin::Block ); }
				break;
			case 2:    // 積んだレンガ
				if ( is_long ) { put( 0.02f, 0.08f, 0.32f, 0.86f, 0.f, 1.10f, Skin::Auto, Paint::Chimney ); put( 0.35f, 0.08f, 0.65f, 0.86f, 0.f, 0.88f, Skin::Auto, Paint::Chimney ); put( 0.68f, 0.08f, 0.98f, 0.86f, 0.f, 1.04f, Skin::Auto, Paint::Chimney ); }
				else           { put( 0.04f, 0.06f, 0.58f, 0.90f, 0.f, 1.10f, Skin::Auto, Paint::Chimney ); put( 0.61f, 0.10f, 0.96f, 0.84f, 0.f, 0.60f, Skin::Auto, Paint::Chimney ); }
				break;
			default:    // 外した室外機の山
				for ( int i = 0; i < ( is_long ? 3 : 1 ); ++i )
				{
					const float from = is_long ? 0.02f + 0.33f * static_cast< float >( i ) : 0.08f, to = from + ( is_long ? 0.30f : 0.82f );
					put( from, 0.06f, to, 0.44f, 0.f, 0.56f, Skin::Unit );
					put( from, 0.50f, to, 0.88f, 0.f, 0.56f, Skin::Unit );
					if ( i != 1 ) { put( from, 0.26f, to, 0.66f, 0.56f, 1.12f, Skin::Unit ); }
				}
				break;
			}
		}
	}

	// 近道の床スイッチ。壁ぎわを通れば踏まない
	auto plate = [&] ( const Rect& r )
	{
		l.traps.push_back( { r, 0.25f, "近道の床スイッチ" } );
		l.trap_marks.push_back( { r, 0.f, 0.05f, Paint::Trap, false, false } );
	};
	plate( { -7.6f, 44.f, -5.8f, 45.2f } );
	plate( { 43.f, -0.9f, 44.0f - 0.4f, 0.4f } );
	plate( { 23.f, 0.f - 14.4f, 24.2f, -13.4f } );

	// --- 広場の屋台。台の高さは、しゃがむと隠れられる ---
	auto stall = [&] ( float cx, float cz, bool along_x, Skin cloth )
	{
		const float a = 1.2f, d = 0.35f;
		const Rect counter = along_x ? Rect{ cx - a, cz - d, cx + a, cz + d } : Rect{ cx - d, cz - a, cx + d, cz + a };
		const Rect canopy  = along_x ? Rect{ cx - a - 0.2f, cz - 0.9f, cx + a + 0.2f, cz + 0.9f } : Rect{ cx - 0.9f, cz - a - 0.2f, cx + 0.9f, cz + a + 0.2f };
		if ( ! b.is_clear( { canopy.min_x - 0.4f, canopy.min_z - 0.4f, canopy.max_x + 0.4f, canopy.max_z + 0.4f }, 0.05f, 2.5f ) ) { return; }
		add( l, counter, low_wall_height, Paint::Cover );
		l.low_walls.push_back( counter );
		l.blocks.push_back( { canopy, 2.35f, 2.42f, Paint::Cover, false, false, cloth } );
		for ( const float px : { canopy.min_x + 0.05f, canopy.max_x - 0.11f } ) { for ( const float pz : { canopy.min_z + 0.05f, canopy.max_z - 0.11f } ) { l.blocks.push_back( { { px, pz, px + 0.06f, pz + 0.06f }, 0.f, 2.36f, Paint::Iron, false, false } ); } }
		b.reserve( { canopy.min_x - 0.3f, canopy.min_z - 0.3f, canopy.max_x + 0.3f, canopy.max_z + 0.3f }, 0.f );
	};
	stall( -5.f, -14.f, true, Skin::ClothRed );    stall( 5.f, -14.f, true, Skin::ClothWhite );   stall( -5.f, -18.5f, true, Skin::ClothYellow ); stall( 5.5f, -18.5f, true, Skin::ClothRed );
	stall( -5.f, 14.f, true, Skin::ClothYellow );  stall( 5.f, 14.f, true, Skin::ClothRed );      stall( -5.5f, 18.5f, true, Skin::ClothWhite );  stall( 5.f, 18.5f, true, Skin::ClothYellow );
	stall( -14.f, -5.f, false, Skin::ClothWhite ); stall( -14.f, 5.f, false, Skin::ClothRed );    stall( -18.5f, 0.f, false, Skin::ClothYellow );
	stall( 14.f, -5.f, false, Skin::ClothYellow ); stall( 14.f, 5.f, false, Skin::ClothWhite );   stall( 18.f, 1.5f, false, Skin::ClothRed );

	// --- 路地の木箱と低い壁。屋根の上の煙突・室外機 ---
	for ( const auto& roof : std::vector< Roof >( b.roofs ) )
	{
		if ( roof.cell_x == 3 && roof.cell_z == 3 ) { continue; }
		if ( const auto spot = find_spot( roof.rect, 1.2f, 0.7f, 0.f, 1.7f, 1.4f ) ) { add( l, spot->rect, 1.7f, Paint::Cover ); }
		if ( b.random( 0.f, 1.f ) < 0.45f )
		{
			if ( const auto spot = find_spot( roof.rect, 0.12f, 1.f, 0.f, 1.2f, 1.4f ) ) { add( l, spot->rect, low_wall_height, Paint::Chimney ); l.low_walls.push_back( spot->rect ); }
		}
	}
	for ( const auto& roof : b.roofs )
	{
		if ( roof.level > 3 || ( roof.cell_x == 0 && roof.cell_z == 0 ) ) { continue; }
		const float y = roof.level * storey;
		int count = 0;
		for ( int trial = 0; trial < 14 && count < 2; ++trial )
		{
			const float px = b.random( roof.rect.min_x + 1.2f, roof.rect.max_x - 1.2f ), pz = b.random( roof.rect.min_z + 1.2f, roof.rect.max_z - 1.2f );
			const Rect r = Builder::around( px, pz, count == 0 ? 0.45f : 0.4f );
			if ( ! b.is_clear( { r.min_x - 1.15f, r.min_z - 1.15f, r.max_x + 1.15f, r.max_z + 1.15f }, y + 0.02f, y + 2.f, false ) || ! b.is_clear( r, y + 0.02f, y + 2.f ) || ! b.has_floor( r, y ) ) { continue; }
			if ( count == 0 ) { b.add_solid( r, y, y + 1.8f, Paint::Chimney ); }
			else              { b.add_solid( r, y, y + 0.95f, Paint::Cover, Skin::Unit ); }
			++count;
		}
	}

	// --- 敵が探すときに見る所 ---
	auto can_stand = [&] ( const Point& p ) { return b.is_clear( Builder::around( p.x, p.z, 0.55f ), p.y + 0.06f, p.y + 1.9f, false ) && b.has_floor( Builder::around( p.x, p.z, 0.3f ), p.y ); };
	for ( const float a : { -48.8f, -42.f, -35.f, -28.f, -21.f, -14.f, -7.f, 0.f, 7.f, 14.f, 21.f, 28.f, 35.f, 42.f, 48.8f } )
	{
		for ( const float c : { -48.8f, -42.f, -35.f, -28.f, -21.f, -14.f, -7.f, 0.f, 7.f, 14.f, 21.f, 28.f, 35.f, 42.f, 48.8f } )
		{
			for ( const auto& [ dx, dz ] : { std::pair{ 0.f, 0.f }, { 0.6f, 0.f }, { -0.6f, 0.f }, { 0.f, 0.6f }, { 0.f, -0.6f } } )
			{
				const Point p{ a + dx, 0.f, c + dz };
				if ( can_stand( p ) ) { l.lookouts.push_back( p ); break; }
			}
		}
	}
	for ( const auto& roof : b.roofs )
	{
		if ( roof.cell_x == 0 && roof.cell_z == 0 ) { continue; }
		for ( const auto& [ u, v ] : { std::pair{ 0.25f, 0.25f }, { 0.75f, 0.75f }, { 0.25f, 0.75f }, { 0.75f, 0.25f } } )
		{
			const Point p{ roof.rect.min_x + ( roof.rect.max_x - roof.rect.min_x ) * u, roof.level * storey, roof.rect.min_z + ( roof.rect.max_z - roof.rect.min_z ) * v };
			if ( can_stand( p ) ) { l.roof_lookouts.push_back( p ); }
		}
	}
	for ( const auto& [ px, pz ] : { std::pair{ 4.5f, 0.f }, { -4.5f, 0.f }, { 0.f, -4.5f }, { 1.f, -1.5f } } ) { l.roof_lookouts.push_back( { px, item_floor, pz } ); }

	// 上の階の廊下は、地上の見る所ではない
	for ( auto i = l.lookouts.begin(); i != l.lookouts.end(); )
	{
		if ( i->y > 0.5f ) { l.roof_lookouts.push_back( * i ); i = l.lookouts.erase( i ); }
		else { ++i; }
	}

	// --- 触れると音が鳴る物。近い道（真ん中へ向かう路地と広場）に多く、外周には少ない ---
	auto can = [&] ( float cx, float cz )
	{
		for ( int trial = 0; trial < 12; ++trial )
		{
			const float px = cx + b.random( -0.9f, 0.9f ), pz = cz + b.random( -1.5f, 1.5f );
			if ( ! b.is_clear( Builder::around( px, pz, 0.25f ), 0.05f, 0.5f, false ) ) { continue; }
			l.cans.push_back( { px, 0.f, pz } );
			return;
		}
	};
	for ( const auto& [ cx, cz ] : { std::pair{ -35.f, -28.f }, { -21.f, -38.f }, { -21.f, -14.f }, { -7.f, -28.f }, { -7.f, -40.f }, { 7.f, -31.5f }, { 21.f, -28.f }, { 21.f, -16.f }, { 35.f, -14.f },
		{ -12.f, -10.f }, { 11.f, -3.f }, { 3.f, 11.5f }, { -11.f, 4.f }, { 2.f, 0.f }, { -20.f, 6.f }, { 20.f, -5.f }, { 7.f, 28.f }, { 7.f, 43.f }, { -7.f, 27.f }, { -21.f, 28.f }, { -35.f, 27.f }, { -35.f, 6.f }, { 21.f, 28.f }, { 35.f, 14.f } } ) { can( cx, cz ); }

	for ( const auto& [ px, pz ] : { std::pair{ -3.5f, -7.2f }, { 4.5f, -7.2f }, { 7.3f, -4.f } } ) { l.cans.push_back( { px, storey, pz } ); }    // 塔の台の、門番から見えない側
	for ( const auto& [ cx, cz ] : { std::pair{ 48.5f, -31.f }, { 48.5f, -11.f }, { 35.f, -21.f }, { -48.5f, 31.f }, { -48.5f, 11.f }, { -35.f, 21.f }, { 17.f, 48.5f }, { -3.f, 48.5f }, { 7.f, 35.f }, { -21.f, -38.f }, { 21.f, -38.f } } ) { can( cx, cz ); }    // 門番の近く

	// 落ちている石 : 屋根・路地の隅（開始の塔の上には、もう置いた）
	auto pickup = [&] ( float cx, float cz, float y, Pickup::Kind kind )
	{
		for ( int trial = 0; trial < 60; ++trial )
		{
			const float px = cx + b.random( -1.6f, 1.6f ), pz = cz + b.random( -1.6f, 1.6f );
			if ( ! b.is_clear( Builder::around( px, pz, 0.3f ), y + 0.05f, y + 0.5f, false ) || ! b.has_floor( Builder::around( px, pz, 0.25f ), y ) ) { continue; }
			if ( std::any_of( l.pickups.begin(), l.pickups.end(), [&] ( const Pickup& p ) { return std::hypot( p.position.x - px, p.position.z - pz ) < 0.8f && std::abs( p.position.y - y ) < 1.f; } ) ) { continue; }
			l.pickups.push_back( { { px, y, pz }, kind } );
			return;
		}
	};
	for ( const auto& [ cx, cz, level ] : { std::array{ -28.f, -42.f, 1.f }, { -28.f, -15.f, 1.f }, { 2.f, -25.f, 3.f }, { 25.f, -42.f, 1.f }, { 42.f, -14.f, 1.f }, { 32.f, 1.f, 1.f }, { -31.f, 1.f, 1.f }, { -28.f, 17.f, 2.f }, { 28.f, 15.f, 2.f }, { 14.f, 28.f, 1.f }, { -14.f, 42.f, 1.f }, { -35.f, -14.f, 0.f }, { 10.f, -7.f, 0.f }, { -9.f, 8.f, 0.f }, { 35.f, 28.f, 0.f }, { -21.f, 35.f, 0.f } } ) { pickup( cx, cz, level * storey, Pickup::Kind::Stone ); }

	// 窓辺の棚の植木鉢
	int pots = 0;
	for ( const auto& roof : std::vector< Roof >( b.roofs ) )
	{
		if ( std::abs( Builder::center( roof.cell_x ) ) > 30.f && std::abs( Builder::center( roof.cell_z ) ) > 30.f ) { continue; }
		if ( ( roof.cell_x == 3 && roof.cell_z == 3 ) || pots >= 18 || b.random( 0.f, 1.f ) < 0.45f ) { continue; }
		const auto spot = find_spot( roof.rect, 0.6f, 0.3f, 0.f, 1.7f, 1.6f );
		if ( ! spot ) { continue; }
		constexpr float top = 1.02f, into = 0.03f;
		Rect r = spot->rect;
		float fx = 0.f, fz = 0.f;
		if ( spot->side == Side::North ) { fz = 1.f; r.min_z -= into; }
		if ( spot->side == Side::South ) { fz = -1.f; r.max_z += into; }
		if ( spot->side == Side::East )  { fx = 1.f; r.min_x -= into; }
		if ( spot->side == Side::West )  { fx = -1.f; r.max_x += into; }
		l.blocks.push_back( { r, top - 0.06f, top, Paint::Iron, false, false } );
		l.pots.push_back( { { ( r.min_x + r.max_x ) * 0.5f + fx * 0.02f, top, ( r.min_z + r.max_z ) * 0.5f + fz * 0.02f }, fx, fz } );
		b.reserve( spot->rect, 0.f );
		++pots;
	}

	// --- 飾り（当たりは無い）: 外壁の室外機、路地に渡した洗濯物、看板 ---
	auto mark = [&] ( const Rect& r, float bottom, float top, Paint paint, Skin skin )
	{
		if ( b.is_clear( r, bottom, top ) ) { l.blocks.push_back( { r, bottom, top, paint, false, false, skin } ); }
	};
	for ( const auto& roof : std::vector< Roof >( b.roofs ) )
	{
		const Rect& r = roof.rect;
		for ( int n = 0; n < roof.level * 3; ++n )
		{
			const float y = 2.75f + storey * static_cast< float >( n / 3 ) + ( n % 3 == 0 ? 0.f : b.random( -0.25f, 0.1f ) );
			if ( y > roof.level * storey - 0.35f ) { continue; }
			const Side side = static_cast< Side >( static_cast< int >( b.random( 0.f, 3.99f ) ) );
			const bool is_x = side == Side::North || side == Side::South;
			float s = is_x ? b.random( r.min_x + 0.5f, r.max_x - 1.3f ) : b.random( r.min_z + 0.5f, r.max_z - 1.3f );
			{
				// 窓にかからないよう、窓と窓の間に付ける
				const float low = is_x ? r.min_x : r.min_z, length = is_x ? r.max_x - r.min_x : r.max_z - r.min_z;
				const float windows = ( std::max )( 1.f, std::round( length / window_pitch ) );
				if ( windows > 1.5f ) { s = low + std::clamp( std::round( ( s + 0.4f - low ) / length * windows ), 1.f, windows - 1.f ) * length / windows - 0.4f; }
			}
			constexpr float d0 = 0.004f, d1 = 0.34f, width = 0.8f;
			const Rect unit = side == Side::North ? Rect{ s, r.max_z + d0, s + width, r.max_z + d1 } : side == Side::South ? Rect{ s, r.min_z - d1, s + width, r.min_z - d0 } : side == Side::East ? Rect{ r.max_x + d0, s, r.max_x + d1, s + width } : Rect{ r.min_x - d1, s, r.min_x - d0, s + width };
			mark( unit, y - 0.3f, y + 0.25f, Paint::Cover, Skin::Unit );
		}
	}
	constexpr Skin cloths[] = { Skin::ClothWhite, Skin::ClothRed, Skin::ClothWhite, Skin::ClothYellow };
	for ( int i = 0; i < 6; ++i )
	{
		for ( int j = 0; j < 7; ++j )
		{
			// 2 階より高い建物に挟まれた路地に、綱を渡して干す
			for ( const bool along_x : { true, false } )
			{
				const float lane = Builder::center( i ) + building, at = Builder::center( j ) + b.random( -4.5f, 4.5f ), y = 3.0f;
				const Rect rope = along_x ? Rect{ lane, at, lane + 2.5f, at + 0.03f } : Rect{ at, lane, at + 0.03f, lane + 2.5f };
				auto is_wall = [&] ( float px, float pz ) { return std::any_of( l.blocks.begin(), l.blocks.end(), [&] ( const Block& q ) { return q.is_solid && q.rect.contains( px, pz ) && q.top >= storey - 0.1f && q.bottom < 2.6f && q.paint != Paint::StairTread; } ); };
				const bool is_held = along_x ? is_wall( lane - 0.3f, at ) && is_wall( lane + 2.8f, at ) : is_wall( at, lane - 0.3f ) && is_wall( at, lane + 2.8f );
				if ( ! is_held || ! b.is_clear( { rope.min_x + 0.01f, rope.min_z - 0.3f, rope.max_x - 0.01f, rope.max_z + 0.3f }, 2.1f, 3.4f ) ) { continue; }
				l.blocks.push_back( { rope, y, y + 0.03f, Paint::Iron, false, false } );
				for ( int n = 0; n < 3; ++n )
				{
					const float s = lane + 0.25f + 0.7f * static_cast< float >( n ), w = 0.45f + 0.1f * static_cast< float >( n % 2 ), h = 0.55f + 0.12f * static_cast< float >( ( n + i ) % 3 );
					const Rect q = along_x ? Rect{ s, at + 0.005f, s + w, at + 0.022f } : Rect{ at + 0.005f, s, at + 0.022f, s + w };
					l.blocks.push_back( { q, y - h, y + 0.02f, Paint::Cover, false, false, cloths[ ( n + i + j ) % 4 ] } );
				}
			}
		}
	}
	// そのほかの道具 : 寄り道の屋根と、番のいる所のそば。取りに行くほど、後が楽になる
	for ( const auto& [ cx, cz, level ] : { std::array{ 25.f, -42.f, 1.f }, { -14.f, 42.f, 1.f }, { -35.f, 8.f, 0.f }, { 42.f, 28.f, 0.f } } ) { pickup( cx, cz, level * storey, Pickup::Kind::Firework ); }
	for ( const auto& [ cx, cz, level ] : { std::array{ 42.f, -14.f, 1.f }, { -31.f, 1.f, 1.f }, { 14.f, 28.f, 1.f }, { -48.5f, -7.f, 0.f } } ) { pickup( cx, cz, level * storey, Pickup::Kind::Smoke ); }
	for ( const auto& [ cx, cz, level ] : { std::array{ 2.f, -25.f, 3.f }, { 28.f, 15.f, 2.f }, { -28.f, 17.f, 2.f } } ) { pickup( cx, cz, level * storey, Pickup::Kind::Umbrella ); }

	// --- 町に何があったかを伝える物。読まなくても進めるが、寄り道すると道具もある。置く物は、ほかの物が決まった後に足す ---
	auto deco = [&] ( const Rect& r, float bottom, float top, Paint paint, Skin skin = Skin::Auto, bool is_solid = false ) { l.blocks.push_back( { r, bottom, top, paint, is_solid, is_solid && bottom < 0.05f, skin } ); };
	auto panel = [&] ( const Point& from, const Point& to, float width, Skin cloth ) { l.rails.push_back( { from, to, width, 0.02f, 0.f, Paint::Cover, cloth } ); };    // 骨に張った布
	auto spar = [&] ( const Point& from, const Point& to ) { l.rails.push_back( { from, to, 0.05f, 0.05f, 0.04f } ); };

	// 屋上の作業場（西の 3 階。開始の塔から見える）: だれかが、傘から始めて、だんだん大きな翼を作り、外壁を越えようとした。
	// 台は、傘 → 小さい翼 → 空。いちばん大きな翼は、外壁のてっぺんの手前に引っかかっている
	{
		const float y = item_floor, wall = -half + 0.03f;
		for ( float px = -47.65f; px < -44.3f; px += 0.42f ) { deco( { px, -10.95f, px + 0.36f, -9.65f }, y, y + 0.035f, Paint::Doorway ); }    // 縁へ向かう、助走の板

		deco( Builder::around( -40.3f, -8.95f, 0.22f ), y, y + 0.5f, Paint::Cover, Skin::Auto, true );
		l.props.push_back( { { -40.3f, y + 0.5f, -8.95f }, Prop::Kind::OpenUmbrella } );

		deco( Builder::around( -42.2f, -8.95f, 0.22f ), y, y + 0.62f, Paint::Cover, Skin::Auto, true );
		panel( { -42.2f, y + 0.70f, -8.95f }, { -41.32f, y + 0.95f, -8.95f }, 0.55f, Skin::ClothWhite );
		panel( { -42.2f, y + 0.70f, -8.95f }, { -42.95f, y + 0.36f, -8.95f }, 0.55f, Skin::ClothYellow );    // 片方が折れている
		spar( { -42.2f, y + 0.72f, -8.95f }, { -41.32f, y + 0.97f, -8.95f } );

		for ( const float pz : { -9.0f, -11.6f } ) { deco( Builder::around( -43.85f, pz, 0.18f ), y, y + 0.72f, Paint::Cover, Skin::Auto, true ); }    // 2 つ並んだ、空の台

		deco( { -47.6f, -14.2f, -46.1f, -13.6f }, y, y + 0.8f, Paint::Cover, Skin::Auto, true );                                                    // 作業台と、余った布
		panel( { -47.4f, y + 0.84f, -13.9f }, { -46.9f, y + 0.84f, -13.9f }, 0.4f, Skin::ClothRed );
		panel( { -47.35f, y + 0.90f, -13.9f }, { -46.95f, y + 0.90f, -13.9f }, 0.36f, Skin::ClothYellow );
		spar( { -46.8f, y + 0.84f, -14.05f }, { -46.2f, y + 0.84f, -13.7f } );
		deco( { -47.6f, -13.4f, -46.9f, -11.7f }, y, y + 0.05f, Paint::Cover, Skin::Cardboard );                                                   // 寝床
		panel( { -47.25f, y + 0.09f, -13.0f }, { -47.25f, y + 0.09f, -11.8f }, 0.62f, Skin::ClothWhite );
		for ( const float px : { -46.7f, -46.55f, -46.62f } ) { l.props.push_back( { { px, y + 0.035f, -12.9f + 0.17f * static_cast< float >( l.props.size() % 3 ) }, Prop::Kind::Can, px * 9.f } ); }
		l.pickups.push_back( { { -45.6f, y, -13.5f }, Pickup::Kind::Umbrella } );

		// 外壁に引っかかった翼。町の布を縫い合わせてある
		panel( { wall + 0.45f, 20.9f, -10.3f }, { wall + 0.45f, 21.9f, -7.7f }, 0.85f, Skin::ClothRed );
		panel( { wall + 0.45f, 20.9f, -10.3f }, { wall + 0.45f, 19.5f, -12.2f }, 0.85f, Skin::ClothYellow );
		spar( { wall + 0.86f, 20.92f, -10.3f }, { wall + 0.86f, 21.92f, -7.7f } );
		spar( { wall + 0.86f, 20.92f, -10.3f }, { wall + 0.86f, 19.52f, -12.2f } );
		deco( { wall + 0.2f, -10.9f, wall + 0.215f, -10.3f }, 18.6f, 20.7f, Paint::Cover, Skin::ClothWhite );
	}

	// 門番の詰め所（南東の中庭）: 取り上げた物が、種類ごとに、きっちり同じ間隔で並ぶ。並べたのはロボット
	{
		constexpr float x0 = 24.87f;
		deco( { x0, -27.8f, x0 + 0.5f, -25.5f }, 0.f, 0.12f, Paint::Iron, Skin::Auto, true );                                                      // 棚
		for ( const float y : { 0.55f, 1.0f, 1.45f } ) { deco( { x0 + 0.01f, -27.79f, x0 + 0.49f, -25.51f }, y - 0.04f, y, Paint::Iron, Skin::Auto, true ); }
		for ( const float z0 : { -27.84f, -25.5f } ) { deco( { x0 + 0.44f, z0, x0 + 0.52f, z0 + 0.04f }, 0.f, 1.6f, Paint::Iron ); }
		constexpr Skin shelf_cloths[] = { Skin::ClothRed, Skin::ClothWhite, Skin::ClothYellow };
		for ( int i = 0; i < 6; ++i )
		{
			const float at = -27.55f + 0.36f * static_cast< float >( i );
			l.props.push_back( { { x0 + 0.25f, 0.12f, at }, Prop::Kind::Pot } );
			for ( int n = 0; n < 3; ++n ) { panel( { x0 + 0.1f, 0.58f + 0.045f * static_cast< float >( n ), at }, { x0 + 0.4f, 0.58f + 0.045f * static_cast< float >( n ), at }, 0.26f, shelf_cloths[ i % 3 ] ); }
			l.props.push_back( { { x0 + 0.25f, 1.035f, at }, Prop::Kind::Can, 1.5708f } );
			l.props.push_back( { { x0 + 0.25f, 1.56f, at }, i % 2 ? Prop::Kind::Firework : Prop::Kind::Slingshot, 1.5708f } );
		}

		deco( { 25.7f, -24.95f, 28.2f, -24.90f }, 1.95f, 2.0f, Paint::Iron );                                                                     // 横棒に掛けた傘
		for ( int i = 0; i < 6; ++i ) { l.props.push_back( { { 25.95f + 0.4f * static_cast< float >( i ), 1.0f, -25.05f }, Prop::Kind::ClosedUmbrella } ); }

		// 屋上で見た物と同じ翼 : 折って、壁に立てかけてある
		panel( { 30.35f, 0.08f, -29.6f }, { 31.0f, 2.3f, -29.6f }, 0.9f, Skin::ClothYellow );
		panel( { 30.25f, 0.08f, -30.5f }, { 30.95f, 2.0f, -30.5f }, 0.8f, Skin::ClothRed );
		spar( { 30.32f, 0.08f, -29.12f }, { 31.0f, 2.4f, -29.12f } );
		l.blocks.push_back( { { 30.5f, -30.9f, 31.15f, -29.1f }, 0.f, 1.8f, Paint::Cover, true, true, Skin::Auto, false } );

		// 門番が力をためる柱
		deco( { 30.72f, -25.45f, 31.12f, -24.95f }, 0.f, 0.08f, Paint::Iron, Skin::Auto, true );
		deco( { 30.98f, -25.3f, 31.1f, -25.1f }, 0.08f, 2.0f, Paint::Iron );
		for ( const float y : { 0.6f, 1.1f, 1.6f } ) { deco( { 30.93f, -25.26f, 30.99f, -25.14f }, y, y + 0.12f, Paint::Cover, Skin::Lamp ); l.lights.push_back( { { 30.95f, y + 0.06f, -25.2f }, { 30.95f, y + 0.06f, -25.2f }, 1.f, 0.62f, 0.22f, 0.4f } ); }

		l.pickups.push_back( { { 25.85f, 0.f, -27.3f }, Pickup::Kind::Smoke } );
		l.pickups.push_back( { { 25.85f, 0.f, -26.5f }, Pickup::Kind::Firework } );
		l.pickups.push_back( { { 26.4f, 0.f, -25.6f }, Pickup::Kind::Umbrella } );
	}

	// 品物が載る台の、四隅の留め具。塔の台と、住まいの空の台を、同じ形にする
	auto holder = [&] ( float px, float pz, float top )
	{
		for ( const float dx : { -0.3f, 0.3f } ) { for ( const float dz : { -0.3f, 0.3f } ) { deco( Builder::around( px + dx, pz + dz, 0.025f ), top, top + 0.24f, Paint::Iron ); } }
	};
	// 台から壁を伝って灯へ届く電線。灯は is_lit のときだけ光る
	auto wire_and_lamps = [&] ( float px, float pz, float wall_z, float y, float height, float from_x, float to_x, int count, bool is_lit )
	{
		constexpr float w = 0.018f;
		if ( wall_z - pz > 0.5f ) { deco( { px - w, pz + 0.35f, px + w, wall_z }, y, y + 0.03f, Paint::Iron ); }
		deco( { px - w, wall_z - 0.03f, px + w, wall_z - 0.001f }, y, y + height, Paint::Iron );
		deco( { from_x, wall_z - 0.03f, to_x, wall_z - 0.001f }, y + height, y + height + 0.03f, Paint::Iron );
		for ( int i = 0; i < count; ++i )
		{
			const float at = from_x + ( to_x - from_x ) * ( static_cast< float >( i ) + 0.5f ) / static_cast< float >( count ), at_z = wall_z - 0.09f;
			deco( Builder::around( at, at_z, 0.05f ), y + height - 0.16f, y + height - 0.03f, Paint::Cover, Skin::Lamp );
			if ( is_lit ) { l.lights.push_back( { { at, y + height - 0.1f, at_z }, { at, y + height - 0.1f, at_z }, 1.f, 0.78f, 0.25f, 0.55f, true } ); }
		}
	};

	// 塔の品物の部屋 : 黄色い品物から電線が延びて、壁の灯がともっている。盗むと消える
	holder( -1.5f, 0.f, item_floor + 0.9f );
	l.lights.push_back( { l.item, l.item, 1.f, 0.78f, 0.25f, 1.1f, true, 0.45f } );
	wire_and_lamps( -1.5f, 0.f, 3.15f, item_floor, 2.3f, -3.0f, 1.6f, 5, true );

	// 屋根の上の住まい（北の 1 階の屋根）: 2 人分の寝床と、明かりを取り上げられた空の台。台も灯も、塔にある物と同じ形。
	// 干した布は、屋上の作業場と外壁の翼に使われた形に、切り取られている
	{
		const float y = storey;
		const float x0 = 27.2f, x1 = 30.9f, z0 = 41.1f, z1 = 43.6f;
		deco( { x0, z1 - 0.05f, x1, z1 }, y, y + 2.12f, Paint::Cover, Skin::Tin, true );
		deco( { x0, z0 + 0.5f, x0 + 0.05f, z1 - 0.05f }, y, y + 2.12f, Paint::Cover, Skin::Tin, true );
		deco( { x0 - 0.1f, z0, x1 + 0.1f, z1 + 0.1f }, y + 2.12f, y + 2.17f, Paint::Cover, Skin::Tin, true );
		for ( const float px : { x0 + 0.02f, x1 - 0.08f } ) { deco( { px, z0 + 0.05f, px + 0.06f, z0 + 0.11f }, y, y + 2.12f, Paint::Iron, Skin::Auto, true ); }

		for ( const float px : { 27.4f, 28.3f } ) { deco( { px, 41.7f, px + 0.72f, 43.4f }, y, y + 0.06f, Paint::Cover, Skin::Cardboard ); }                    // 2 つの寝床
		panel( { 27.76f, y + 0.10f, 43.1f }, { 27.76f, y + 0.10f, 41.85f }, 0.62f, Skin::ClothWhite );                                                        // 片方は、使ったまま
		for ( int n = 0; n < 3; ++n ) { panel( { 28.42f, y + 0.09f + 0.045f * static_cast< float >( n ), 43.1f }, { 28.9f, y + 0.09f + 0.045f * static_cast< float >( n ), 43.1f }, 0.36f, Skin::ClothWhite ); }    // もう片方は、畳んである
		deco( { 29.2f, 42.8f, 29.9f, 43.4f }, y, y + 0.36f, Paint::Cover, Skin::Auto, true );                                                                 // 低い机と、2 つの缶
		l.props.push_back( { { 29.38f, y + 0.395f, 43.02f }, Prop::Kind::Can, 0.4f } );
		l.props.push_back( { { 29.70f, y + 0.395f, 43.15f }, Prop::Kind::Can, 1.2f } );
		for ( const float pz : { 41.45f, 41.85f, 42.25f } ) { l.props.push_back( { { 30.62f, y, pz }, Prop::Kind::Pot } ); }

		deco( { 30.1f, 42.75f, 30.8f, 43.45f }, y, y + 0.9f, Paint::Cover, Skin::Auto, true );                                                                // 空の台と、消えた灯
		holder( 30.45f, 43.1f, y + 0.9f );
		wire_and_lamps( 30.45f, 43.1f, z1 - 0.05f, y, 1.95f, 27.5f, 30.7f, 4, false );

		constexpr float line_x = 26.45f, line_y = 1.95f;                                                                                                      // 物干し
		for ( const float pz : { 40.7f, 43.9f } ) { deco( Builder::around( line_x, pz, 0.03f ), y, y + line_y + 0.05f, Paint::Iron ); }
		deco( { line_x - 0.012f, 40.7f, line_x + 0.012f, 43.9f }, y + line_y, y + line_y + 0.025f, Paint::Iron );
		auto cloth = [&] ( float from, float to, float low, float high, Skin skin ) { deco( { line_x - 0.018f, from, line_x + 0.018f, to }, y + low, y + high, Paint::Cover, skin ); };
		cloth( 40.85f, 41.45f, 1.15f, 1.97f, Skin::ClothWhite );
		for ( const auto& [ from, skin ] : { std::pair{ 41.6f, Skin::ClothRed }, { 42.75f, Skin::ClothYellow } } )    // 真ん中が、四角く切り取られた布
		{
			cloth( from, from + 1.02f, 1.80f, 1.97f, skin );
			cloth( from, from + 0.13f, 0.75f, 1.80f, skin );
			cloth( from + 0.89f, from + 1.02f, 0.95f, 1.80f, skin );
		}
		l.pickups.push_back( { { 29.2f, y, 41.9f }, Pickup::Kind::Smoke } );
	}

	// --- 光る硬貨 : 寄り道の先へ、順に拾いながら着く。滑車では、滑る間に続けて拾える ---
	auto coin = [&] ( float px, float floor, float pz ) { l.coins.push_back( { { px, floor + Coin::height, pz } } ); };
	// 路地から、屋上の作業場へ上がる階段
	for ( const auto& [ px, floor, pz ] : { std::array{ -26.35f, 0.71f, -20.15f }, { -23.85f, 2.31f, -20.15f }, { -25.1f, storey, -18.4f }, { -26.85f, 3.73f, -17.65f }, { -26.85f, 5.33f, -15.15f }, { -30.85f, 2 * storey, -16.15f },
		{ -35.85f, 2 * storey, -16.15f }, { -40.6f, 2 * storey, -15.9f }, { -45.6f, 6.93f, -14.9f }, { -43.1f, 8.53f, -14.9f } } ) { coin( px, floor, pz ); }
	// 門番の詰め所の中まで
	for ( const auto& [ px, pz ] : { std::pair{ 17.25f, -21.75f }, { 19.75f, -21.75f }, { 22.25f, -21.75f }, { 24.75f, -21.75f }, { 27.25f, -21.75f }, { 28.75f, -22.75f }, { 28.75f, -25.25f }, { 28.f, -27.f } } ) { coin( px, 0.f, pz ); }
	// 屋根の上の住まいまで
	for ( const auto& [ px, floor, pz ] : { std::array{ 20.2f, 0.f, 28.4f }, { 20.2f, 0.f, 30.9f }, { 20.2f, 0.f, 33.4f }, { 20.2f, 0.f, 35.9f }, { 21.45f, 0.53f, 37.15f }, { 21.45f, 2.13f, 39.65f }, { 22.45f, storey, 40.65f }, { 24.95f, storey, 40.65f }, { 28.7f, storey, 40.65f } } ) { coin( px, floor, pz ); }
	// 細い渡り道 : 風にあおられながら、どこまで拾うか
	if ( ! l.beams.empty() )
	{
		const auto& first = l.beams.front();
		for ( int i = 0; i < 6; ++i ) { coin( first.rect.min_x + ( first.rect.max_x - first.rect.min_x ) * ( i + 1.f ) / 7.f, first.top, ( first.rect.min_z + first.rect.max_z ) * 0.5f ); }
	}
	for ( const auto& line : l.ziplines )
	{
		const Point d{ line.to.x - line.from.x, line.to.y - line.from.y, line.to.z - line.from.z };
		const int count = std::clamp( static_cast< int >( std::hypot( d.x, d.z ) / 5.f ), 4, 10 );
		for ( int i = 0; i < count; ++i )
		{
			const float t = 0.12f + 0.76f * static_cast< float >( i ) / static_cast< float >( count - 1 );
			l.coins.push_back( { { line.from.x + d.x * t, line.from.y + d.y * t - 1.35f, line.from.z + d.z * t } } );    // 滑っている体の、胸の前
		}
	}

	return l;
}

} // namespace blue_sky::chase_stage
