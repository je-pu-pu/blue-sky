#pragma once

#include "ChaseStageLayout.h"

/// 隠れ場所の、中から見た形。外を見るすき間のほかは、すべてふさがっている。
/// トタン板の陰には無い : 外から見えている板の裏に、そのまま入る
namespace blue_sky::chase_stage
{

struct InteriorPart
{
	Rect rect;
	float bottom, top;
	Skin skin;
	float light;        ///< 明るさ（中は暗く、すき間の縁だけ外の光が当たる）
};

/// すき間の下と上の高さ (m)
struct Slit { float bottom, top; };

inline Slit get_slit( const Hideout& h )
{
	switch ( h.kind )
	{
	case HideoutKind::Bin:   return { h.eye_height - 0.14f, h.eye_height + 0.01f };    // ふたがかぶさっていて、水平より上は見えない
	case HideoutKind::Car:   return { h.eye_height - 0.08f, h.eye_height + 0.30f };    // 外から見える窓と同じ高さ
	default:                 return { h.eye_height - 0.05f, h.eye_height + 0.04f };
	}
}

inline std::vector< InteriorPart > make_interior( const Hideout& h )
{
	std::vector< InteriorPart > parts;
	const Slit slit = get_slit( h );
	auto add = [&] ( const Rect& r, float bottom, float top, Skin skin, float light ) { parts.push_back( { r, bottom, top, skin, light } ); };

	// 四方の壁の、高さ bottom から top まで
	auto walls = [&] ( const Rect& r, float t, float bottom, float top, Skin skin, float light )
	{
		add( { r.min_x, r.min_z, r.max_x, r.min_z + t }, bottom, top, skin, light );
		add( { r.min_x, r.max_z - t, r.max_x, r.max_z }, bottom, top, skin, light );
		add( { r.min_x, r.min_z + t, r.min_x + t, r.max_z - t }, bottom, top, skin, light );
		add( { r.max_x - t, r.min_z + t, r.max_x, r.max_z - t }, bottom, top, skin, light );
	};
	// 外の光が当たる、すき間の縁
	auto rim = [&] ( const Rect& r, float t, Skin skin )
	{
		walls( r, t, slit.bottom, slit.bottom + 0.008f, skin, 1.25f );
		walls( r, t, slit.top - 0.008f, slit.top, skin, 0.7f );
	};

	const Rect r = { h.rect.min_x + 0.02f, h.rect.min_z + 0.02f, h.rect.max_x - 0.02f, h.rect.max_z - 0.02f };
	const float x = ( r.min_x + r.max_x ) * 0.5f, z = ( r.min_z + r.max_z ) * 0.5f;

	switch ( h.kind )
	{
	case HideoutKind::Bin:
		walls( r, 0.03f, 0.f, slit.bottom, Skin::Bin, 0.42f );
		walls( r, 0.02f, slit.top, slit.top + 0.14f, Skin::Tin, 0.30f );
		add( r, slit.top + 0.13f, slit.top + 0.17f, Skin::Tin, 0.26f );    // 頭の上のふた
		rim( r, 0.03f, Skin::Tin );
		// 底にたまったごみ袋・箱
		add( { r.min_x + 0.04f, r.min_z + 0.04f, r.max_x - 0.04f, r.max_z - 0.04f }, 0.f, 0.22f, Skin::Rubber, 0.8f );
		add( { r.min_x + 0.05f, r.min_z + 0.06f, x - 0.05f, z - 0.04f }, 0.2f, 0.46f, Skin::Cardboard, 0.45f );
		add( { x + 0.06f, z + 0.02f, r.max_x - 0.05f, r.max_z - 0.06f }, 0.2f, 0.52f, Skin::Rubber, 1.6f );
		add( { x + 0.12f, r.min_z + 0.08f, r.max_x - 0.08f, z - 0.12f }, 0.2f, 0.30f, Skin::Tin, 0.5f );
		break;

	case HideoutKind::Car:
	{
		// 外から見た車と同じ寸法 : 窓のまわりの中に座り、窓の外に、自分の車の前と後ろが見える
		const bool along_x = ( r.max_x - r.min_x ) > ( r.max_z - r.min_z );
		auto put = [&] ( float a0, float b0, float a1, float b1, float bottom, float top, Skin skin, float light )    // a : 車の前後、b : 左右（真ん中からの距離）
		{
			add( along_x ? Rect{ x + a0, z + b0, x + a1, z + b1 } : Rect{ x + b0, z + a0, x + b1, z + a1 }, bottom, top, skin, light );
		};
		constexpr float rear = -0.8f, front = 0.7f, side_out = 0.42f, end = 1.3f, roof = 1.3f;
		const Rect cabin = along_x ? Rect{ x + rear, z - side_out, x + front, z + side_out } : Rect{ x - side_out, z + rear, x + side_out, z + front };

		walls( cabin, 0.04f, 0.15f, slit.bottom, Skin::Rubber, 1.5f );                    // 扉の内張り
		walls( cabin, 0.03f, slit.top, roof, Skin::Metal, 0.6f );                         // 窓の上の枠
		rim( cabin, 0.04f, Skin::Metal );
		add( cabin, 0.12f, 0.16f, Skin::Rubber, 0.7f );
		add( cabin, roof, roof + 0.06f, Skin::Metal, 0.45f );                             // 屋根
		put( front, -0.5f, end, 0.5f, 0.3f, 0.8f, Skin::Car, 1.f );                       // 車の前
		put( -end, -0.5f, rear, 0.5f, 0.3f, 0.8f, Skin::Car, 1.f );                       // 車の後ろ
		for ( const float side : { -1.f, 1.f } )
		{
			const float p = side * side_out, q = p - side * 0.05f;
			for ( const float a : { rear, -0.10f, front - 0.06f } ) { put( a, ( std::min )( p, q ), a + 0.06f, ( std::max )( p, q ), slit.bottom, roof, Skin::Metal, 0.7f ); }    // 窓の柱
			put( 0.20f, ( std::min )( side * 0.05f, side * 0.36f ), 0.30f, ( std::max )( side * 0.05f, side * 0.36f ), 0.16f, 0.66f, Skin::Seat, 0.9f );       // 前の座席の背
			put( rear + 0.06f, ( std::min )( side * 0.03f, side * 0.36f ), -0.32f, ( std::max )( side * 0.03f, side * 0.36f ), 0.16f, 0.44f, Skin::Seat, 0.8f );  // 後ろの座席
		}
		put( front - 0.20f, -side_out + 0.04f, front - 0.04f, side_out - 0.04f, 0.40f, slit.bottom - 0.02f, Skin::Rubber, 2.0f );    // 計器盤
		put( front - 0.22f, 0.10f, front - 0.20f, 0.32f, slit.bottom - 0.18f, slit.bottom - 0.06f, Skin::Lamp, 0.35f );              // 計器
		put( front - 0.30f, 0.06f, front - 0.27f, 0.34f, slit.bottom - 0.06f, slit.bottom - 0.035f, Skin::Metal, 0.8f );             // ハンドル
		for ( const float p : { 0.06f, 0.31f } ) { put( front - 0.30f, p, front - 0.27f, p + 0.03f, slit.bottom - 0.28f, slit.bottom - 0.06f, Skin::Metal, 0.6f ); }
		break;
	}

	case HideoutKind::Tin:
		break;

	case HideoutKind::Boxes:
	{
		// 体のまわりの 1 箱ぶんだけ、中が見える
		const Rect box = { x - ( std::min )( 0.55f, x - r.min_x ), z - ( std::min )( 0.6f, z - r.min_z ), x + ( std::min )( 0.55f, x - r.min_x ), z + ( std::min )( 0.6f, z - r.min_z ) };
		walls( box, 0.02f, 0.f, slit.bottom, Skin::Cardboard, 0.50f );
		walls( box, 0.02f, slit.top, 1.30f, Skin::Cardboard, 0.42f );
		rim( box, 0.02f, Skin::Cardboard );
		add( box, 0.f, 0.03f, Skin::Cardboard, 0.35f );
		add( { box.min_x, box.min_z, x - 0.012f, box.max_z }, 1.29f, 1.32f, Skin::Cardboard, 0.36f );    // 閉じたふた。合わせ目から光がもれる
		add( { x + 0.012f, box.min_z, box.max_x, box.max_z }, 1.29f, 1.32f, Skin::Cardboard, 0.40f );
		add( { box.min_x + 0.04f, box.max_z - 0.42f, box.min_x + 0.34f, box.max_z - 0.05f }, 0.03f, 0.40f, Skin::Cardboard, 0.6f );
		break;
	}
	}
	return parts;
}

} // namespace blue_sky::chase_stage
