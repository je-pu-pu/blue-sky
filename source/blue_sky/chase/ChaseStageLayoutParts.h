#pragma once

#include "ChaseStageLayout.h"

/// 配置を組み立てる部品（壁・建物・階段・手すり・板）。2 つのステージの組み立て（ChaseStageLayout.cpp・ChaseStageLayoutLarge.cpp）だけが使う
namespace blue_sky::chase_stage
{

namespace detail
{


struct Door { Side side; float from, to; };

constexpr float wall_thickness = 0.4f;
constexpr float door_height    = 2.4f;
constexpr float roof_thickness = 0.3f;

inline void add( Layout& l, const Rect& r, float top, Paint paint, Skin skin = Skin::Auto )
{
	l.blocks.push_back( { r, 0.f, top, paint, true, true, skin } );
}

/// 柱や枠の箱 : 当たりがあり、通り抜けられない（道をふさぐほどの大きさではないので、歩ける所の計算には入れない）
inline void add_pillar( Layout& l, const Rect& r, float bottom, float top, Paint paint )
{
	l.blocks.push_back( { r, bottom, top, paint, true, false } );
}

/// 見た目だけの箱（当たりも、道への影響も無い）
inline void add_mark( Layout& l, const Rect& r, float bottom, float top, Paint paint )
{
	l.blocks.push_back( { r, bottom, top, paint, false, false } );
}

/// 入口の枠（左右の柱と上の梁）を、壁から少し出して付ける
inline void add_door_frame( Layout& l, const Rect& opening, float height = door_height, float base = 0.f )
{
	const float foot = base > 0.f ? base - 0.012f : 0.f;    // 上の階では、枠の底を床の面とずらす
	constexpr float out = 0.08f, width = 0.15f, into = 0.02f;    // into : 壁の中へ少し入れて、面が重ならないようにする
	const bool along_x = ( opening.max_x - opening.min_x ) > ( opening.max_z - opening.min_z );
	Rect a = opening, b = opening, top = opening;

	if ( along_x )
	{
		a.min_z = b.min_z = top.min_z = opening.min_z - out;
		a.max_z = b.max_z = top.max_z = opening.max_z + out;
		a.min_x = top.min_x = opening.min_x - into;
		b.max_x = top.max_x = opening.max_x + into;
		a.max_x = opening.min_x + width;
		b.min_x = opening.max_x - width;
	}
	else
	{
		a.min_x = b.min_x = top.min_x = opening.min_x - out;
		a.max_x = b.max_x = top.max_x = opening.max_x + out;
		a.min_z = top.min_z = opening.min_z - into;
		b.max_z = top.max_z = opening.max_z + into;
		a.max_z = opening.min_z + width;
		b.min_z = opening.max_z - width;
	}

	add_pillar( l, a, foot, base + height, Paint::Doorway );
	add_pillar( l, b, foot, base + height, Paint::Doorway );
	add_mark( l, top, base + height - width, base + height + 0.05f, Paint::Doorway );
}

/// 中に入れる建物。入口は各辺に 1 つまで。hole があれば屋根に穴を開ける
inline void add_building( Layout& l, const Rect& r, float height, Paint paint, const std::vector< Door >& doors, const Rect* hole = nullptr )
{
	const float t = wall_thickness;

	for ( const Side side : { Side::North, Side::East, Side::South, Side::West } )
	{
		const bool along_x = ( side == Side::North || side == Side::South );
		Rect wall = r;

		if ( side == Side::North ) { wall.min_z = r.max_z - t; }
		if ( side == Side::South ) { wall.max_z = r.min_z + t; }
		if ( side == Side::East )  { wall.min_x = r.max_x - t; wall.min_z += t; wall.max_z -= t; }
		if ( side == Side::West )  { wall.max_x = r.min_x + t; wall.min_z += t; wall.max_z -= t; }

		const Door* door = nullptr;
		for ( const auto& d : doors ) { if ( d.side == side ) { door = & d; } }

		if ( ! door )
		{
			add( l, wall, height, paint );
			continue;
		}

		Rect before = wall, after = wall, opening = wall;
		if ( along_x ) { before.max_x = opening.min_x = door->from; after.min_x = opening.max_x = door->to; }
		else           { before.max_z = opening.min_z = door->from; after.min_z = opening.max_z = door->to; }

		add( l, before, height, paint );
		add( l, after,  height, paint );
		l.blocks.push_back( { opening, door_height, height, paint, true, false } );   // 入口の上の壁
		add_door_frame( l, opening );
		l.passages.push_back( opening );
	}

	auto roof = [&] ( const Rect& part ) { l.blocks.push_back( { part, height, height + roof_thickness, paint, true, false } ); };

	if ( hole )
	{
		roof( { r.min_x, r.min_z, r.max_x, hole->min_z } );
		roof( { r.min_x, hole->max_z, r.max_x, r.max_z } );
		roof( { r.min_x, hole->min_z, hole->min_x, hole->max_z } );
		roof( { hole->max_x, hole->min_z, r.max_x, hole->max_z } );
	}
	else
	{
		roof( r );
	}
}

/// 中央の建物。北と南に入口があり、屋根に穴が開いている。step_x より東と step_z より南は、屋根が一段低い
inline void add_center_building( Layout& l, const Rect& r, float step_x, float step_z, const Rect& hole )
{
	constexpr float t = wall_thickness, high = 4.f, low = center_rim_height - roof_thickness, door_from = -1.f, door_to = 1.f, riser = 0.3f;
	const Paint paint = Paint::Center;

	// 北と西の壁は、低い所と高い所に分かれる
	add( l, { r.min_x, r.max_z - t, door_from, r.max_z }, high, paint );
	add( l, { door_to, r.max_z - t, step_x, r.max_z },    high, paint );
	add( l, { step_x, r.max_z - t, r.max_x, r.max_z },    low,  paint );
	add( l, { r.min_x, step_z, r.min_x + t, r.max_z - t }, high, paint );
	add( l, { r.min_x, r.min_z + t, r.min_x + t, step_z }, low,  paint );
	add( l, { r.min_x, r.min_z, door_from, r.min_z + t }, low, paint );
	add( l, { door_to, r.min_z, r.max_x, r.min_z + t },   low, paint );
	add( l, { r.max_x - t, r.min_z + t, r.max_x, r.max_z - t }, low, paint );

	auto over = [&] ( const Rect& part, float bottom, float top ) { l.blocks.push_back( { part, bottom, top, paint, true, false } ); };
	over( { door_from, r.max_z - t, door_to, r.max_z }, door_height, high );    // 北の入口の上の壁

	// 段差の壁
	over( { r.min_x + t, step_z, step_x, step_z + riser },            low, high );
	over( { step_x - riser, step_z + riser, step_x, r.max_z - t },    low, high );

	// 高い屋根（穴がある）と、低いふち
	over( { r.min_x, step_z, step_x, hole.min_z },            high, high + roof_thickness );
	over( { r.min_x, hole.max_z, step_x, r.max_z },           high, high + roof_thickness );
	over( { r.min_x, hole.min_z, hole.min_x, hole.max_z },    high, high + roof_thickness );
	over( { hole.max_x, hole.min_z, step_x, hole.max_z },     high, high + roof_thickness );
	over( { r.min_x, r.min_z, r.max_x, step_z }, low, center_rim_height );
	over( { step_x, step_z, r.max_x, r.max_z },  low, center_rim_height );

	for ( const Rect& opening : { Rect{ door_from, r.max_z - t, door_to, r.max_z }, Rect{ door_from, r.min_z, door_to, r.min_z + t } } )
	{
		add_door_frame( l, opening );
		l.passages.push_back( opening );
	}
}

/// 開始の所で、目の前の木箱に石を載せる
inline void add_first_stones( Layout& l, float x, float floor, float z )
{
	constexpr float size = 0.24f, height = 0.42f;
	l.blocks.push_back( { { x - size, z - size, x + size, z + size }, floor, floor + height, Paint::Cover, true, false } );
	l.pickups.push_back( { { x, floor + height, z }, Pickup::Kind::Stone } );
}

/// 落ちるのを防ぐ低い手すり。見下ろす邪魔にならない高さ（ひざ）で、歩いては越えられず、跳べば越えられる。line は、屋根のふちに沿う細長い範囲
inline void add_guard( Layout& l, const Rect& line, float floor )
{
	constexpr float height = 0.45f;
	l.blocks.push_back( { line, floor + height - 0.05f, floor + height, Paint::Iron, true, false } );

	constexpr float post = 0.03f;
	const float dx = line.max_x - line.min_x, dz = line.max_z - line.min_z;
	const float x = ( line.min_x + line.max_x ) * 0.5f, z = ( line.min_z + line.max_z ) * 0.5f;
	const int count = static_cast< int >( std::ceil( ( std::max )( dx, dz ) / 1.3f ) );
	for ( int i = 0; i <= count; ++i )
	{
		const float k = ( static_cast< float >( i ) / count - 0.5f ) * 0.96f;
		const float px = dx > dz ? x + dx * k : x, pz = dx > dz ? z : z + dz * k;
		l.blocks.push_back( { { px - post, pz - post, px + post, pz + post }, floor, floor + height - 0.02f, Paint::Iron, false, false } );
	}
}

/// 板を渡す。見た目は傾いた 1 枚（シーンが作る）、当たりは描かない細かい段（傾いた面だと滑り落ちるため）
inline void add_plank( Layout& l, const Rect& r, const Point& low, const Point& high )
{
	l.planks.push_back( { r, low, high } );

	const bool along_x = std::abs( high.x - low.x ) > std::abs( high.z - low.z );
	const float rise = high.y - low.y;
	const int count = static_cast< int >( std::ceil( rise / 0.08f ) );
	for ( int i = 0; i < count; ++i )
	{
		const float a = static_cast< float >( i ) / count, b = static_cast< float >( i + 1 ) / count;
		Rect part = r;
		if ( along_x ) { const float p = low.x + ( high.x - low.x ) * a, q = low.x + ( high.x - low.x ) * b; part.min_x = ( std::min )( p, q ); part.max_x = ( std::max )( p, q ); }
		else           { const float p = low.z + ( high.z - low.z ) * a, q = low.z + ( high.z - low.z ) * b; part.min_z = ( std::min )( p, q ); part.max_z = ( std::max )( p, q ); }
		const float top = low.y + rise * b;
		l.blocks.push_back( { part, top - 0.14f, top, Paint::Doorway, true, false, Skin::Auto, false } );
	}
}

/// 鉄の外階段。start から、x か z の大きい方へ上がる。段の数は高さから、長さは段の数から決まる。上の段の高さが屋根と同じになる
/// base : 上りはじめる床の高さ。段の裏は空いている（見た目も当たりも、薄い踏み板だけ）。rail_side : 手すりを付ける側（進む向きに直角な軸の、-1 か 1）
inline void add_stairs( Layout& l, float start, float side_min, float side_max, float height, bool along_x, int rail_side, float base = 0.f )
{
	constexpr float plate = 0.04f, nosing = 0.025f, post = 0.025f;    // 踏み板の厚さ・縁の出（段鼻）・支柱の太さの半分
	const int count = static_cast< int >( std::ceil( height / stair_step ) );
	const float rise = height / count;
	auto make_rect = [&] ( float from, float to, float a, float b ) { return along_x ? Rect{ from, a, to, b } : Rect{ a, from, b, to }; };

	l.stairs.push_back( make_rect( start, start + stair_tread * count, side_min, side_max ) );

	for ( int i = 0; i < count; ++i )
	{
		const float from = start + stair_tread * i, top = base + rise * ( i + 1 );
		l.blocks.push_back( { make_rect( from - nosing, from + stair_tread, side_min + 0.03f, side_max - 0.03f ), top - plate, top, Paint::StairTread, true, base < 0.01f } );
	}

	auto make_point = [&] ( float i, float up, float side ) { const float p = start + stair_tread * ( i + 0.5f ), y = base + rise * ( i + 1.f ) + up; return along_x ? Point{ p, y, side } : Point{ side, y, p }; };

	// 段を両側から支える、斜めの鉄骨
	const float last = count - 1.f;
	for ( const float side : { side_min + 0.02f, side_max - 0.02f } ) { l.rails.push_back( { make_point( 0.f, 0.05f, side ), make_point( last, 0.05f, side ), 0.05f, 0.26f, 0.12f } ); }

	// 手すり : 段の鼻から 0.9m の高さに沿う棒 2 本と、4 段ごとの支柱。壁の側は壁があるので付けない
	const float side = rail_side > 0 ? side_max - 0.02f : side_min + 0.02f;
	for ( const float up : { 0.9f, 0.5f } ) { l.rails.push_back( { make_point( 0.f, up, side ), make_point( last, up, side ), 0.05f, 0.05f, 0.1f } ); }
	auto add_post = [&] ( float i, float bottom, float up )
	{
		const Point p = make_point( i, up, side );
		l.blocks.push_back( { { p.x - post, p.z - post, p.x + post, p.z + post }, bottom < 0.f ? p.y - up : bottom, p.y, Paint::Iron, false, false } );
	};
	for ( float i = 0.f; i < last; i += 4.f ) { add_post( i, -1.f, 0.88f ); }
	add_post( last, -1.f, 0.88f );

	// 地面から鉄骨を支える柱
	for ( const float i : { last * 0.55f, last - 0.3f } ) { add_post( i, base, -0.12f ); }
}

} // namespace detail

} // namespace blue_sky::chase_stage
