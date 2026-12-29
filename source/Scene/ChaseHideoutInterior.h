#pragma once

#include "ChaseStageLayout.h"

/// 隠れ場所の、中から見た形。外を見るすき間のほかは、すべてふさがっている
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
	case HideoutKind::Car:   return { h.eye_height - 0.08f, h.eye_height + 0.09f };
	case HideoutKind::Tin:   return { h.eye_height - 0.05f, h.eye_height + 0.05f };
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
		const bool along_x = ( r.max_x - r.min_x ) > ( r.max_z - r.min_z );
		auto put = [&] ( float a0, float b0, float a1, float b1, float bottom, float top, Skin skin, float light )    // a : 車の前後、b : 左右（真ん中からの距離）
		{
			add( along_x ? Rect{ x + a0, z + b0, x + a1, z + b1 } : Rect{ x + b0, z + a0, x + b1, z + a1 }, bottom, top, skin, light );
		};
		const float a = ( along_x ? r.max_x - r.min_x : r.max_z - r.min_z ) * 0.5f, b = ( along_x ? r.max_z - r.min_z : r.max_x - r.min_x ) * 0.5f;

		walls( r, 0.04f, 0.15f, slit.bottom, Skin::Rubber, 1.5f );                      // 扉の内張り
		walls( r, 0.02f, slit.top, slit.top + 0.30f, Skin::Cardboard, 0.42f );           // 窓に立てかけた日よけの段ボール
		rim( r, 0.04f, Skin::Metal );
		add( r, 0.12f, 0.16f, Skin::Rubber, 0.7f );
		add( r, slit.top + 0.28f, slit.top + 0.33f, Skin::Rubber, 1.1f );               // 天井
		for ( const float side : { -1.f, 1.f } )
		{
			const float p = side * ( b - 0.05f );
			put( -0.36f, ( std::min )( p, p - side * 0.05f ), -0.28f, ( std::max )( p, p - side * 0.05f ), 0.15f, slit.top + 0.29f, Skin::Rubber, 1.3f );    // 窓の柱
			put( 0.34f, ( std::min )( side * 0.06f, side * ( b - 0.08f ) ), 0.46f, ( std::max )( side * 0.06f, side * ( b - 0.08f ) ), 0.42f, slit.bottom - 0.03f, Skin::Seat, 0.9f );    // 前の座席の背
			put( -0.95f, ( std::min )( side * 0.04f, side * ( b - 0.07f ) ), -0.40f, ( std::max )( side * 0.04f, side * ( b - 0.07f ) ), 0.16f, 0.44f, Skin::Seat, 0.8f );    // 後ろの座席
		}
		put( a - 0.42f, -b + 0.05f, a - 0.05f, b - 0.05f, 0.45f, slit.bottom - 0.02f, Skin::Rubber, 2.0f );    // 計器盤
		put( a - 0.44f, 0.10f, a - 0.41f, 0.34f, slit.bottom - 0.20f, slit.bottom - 0.05f, Skin::Lamp, 0.35f );    // 計器
		put( a - 0.56f, 0.06f, a - 0.53f, 0.38f, slit.bottom - 0.05f, slit.bottom - 0.025f, Skin::Metal, 0.8f );     // ハンドルの上の縁
		put( a - 0.56f, 0.06f, a - 0.53f, 0.09f, slit.bottom - 0.30f, slit.bottom - 0.05f, Skin::Metal, 0.6f );
		put( a - 0.56f, 0.35f, a - 0.53f, 0.38f, slit.bottom - 0.30f, slit.bottom - 0.05f, Skin::Metal, 0.6f );
		break;
	}

	case HideoutKind::Tin:
		walls( r, 0.02f, 0.f, slit.bottom, Skin::Tin, 0.48f );
		walls( r, 0.02f, slit.top, 2.15f, Skin::Tin, 0.40f );
		rim( r, 0.02f, Skin::Tin );
		for ( const float px : { r.min_x + 0.03f, r.max_x - 0.09f } )    // 板を支える角材
		{
			for ( const float pz : { r.min_z + 0.03f, r.max_z - 0.09f } ) { add( { px, pz, px + 0.06f, pz + 0.06f }, 0.f, 2.1f, Skin::Auto, 0.5f ); }
		}
		add( { r.min_x + 0.09f, r.min_z + 0.03f, r.max_x - 0.09f, r.min_z + 0.07f }, 1.02f, 1.10f, Skin::Auto, 0.5f );
		add( { r.min_x + 0.03f, r.min_z + 0.09f, r.min_x + 0.07f, r.max_z - 0.09f }, 1.02f, 1.10f, Skin::Auto, 0.5f );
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
