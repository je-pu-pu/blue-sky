#pragma once

#include <imgui.h>

#include <algorithm>
#include <cmath>

/**
 * 双眼鏡をのぞいている見え方（本編の望遠鏡と、追いかけっこの双眼鏡で使う）
 *
 * 2 つの丸がつながった視界の外を、黒くする。大きさは画面の高さを 1 とする。
 */
namespace blue_sky::binocular_view
{

constexpr float radius   = 0.46f;    ///< 丸い視界 1 つの半径
constexpr float spread   = 0.30f;    ///< 画面の中央から、それぞれの丸の中心までの横の長さ
constexpr float softness = 0.035f;   ///< 縁のぼけの幅

/// 画面の中央から angle の向きに進んだとき、2 つの丸を合わせた視界の端までの長さ
inline float edge( float angle )
{
	const float x = spread * std::abs( std::cos( angle ) ), y = spread * std::sin( angle );
	return x + std::sqrt( radius * radius - y * y );
}

/// amount : 0 は目に当てていない（黒い所は画面の外）、1 はのぞいている
inline void draw( float amount )
{
	if ( amount <= 0.f ) { return; }

	const ImVec2 size = ImGui::GetIO().DisplaySize;
	const ImVec2 center( size.x * 0.5f, size.y * 0.5f );
	const float scale = size.y * ( 1.f + 2.2f * ( 1.f - amount ) * ( 1.f - amount ) );    // 目に近づけるにつれて、縁が画面の外から寄ってくる
	const float far_away = size.x + size.y;

	// 中央から外へ、輪を重ねる : 透明 → うっすら暗い → 縁でまっ黒 → 画面の外まで黒
	constexpr int count = 180, rings = 4;
	const ImU32 colors[ rings ] = { IM_COL32( 0, 0, 0, 0 ), IM_COL32( 0, 0, 0, 70 ), IM_COL32( 0, 0, 0, 255 ), IM_COL32( 0, 0, 0, 255 ) };

	auto* list = ImGui::GetForegroundDrawList();
	list->PrimReserve( count * ( rings - 1 ) * 6, count * rings );
	const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
	const unsigned int base = list->_VtxCurrentIdx;

	for ( int i = 0; i < count; ++i )
	{
		for ( int k = 0; k < rings - 1; ++k )
		{
			const unsigned int a = base + i * rings + k, b = base + ( i + 1 ) % count * rings + k;
			for ( const unsigned int index : { a, a + 1, b + 1, a, b + 1, b } ) { list->PrimWriteIdx( static_cast< ImDrawIdx >( index ) ); }
		}
	}
	for ( int i = 0; i < count; ++i )
	{
		const float angle = 6.2831853f * i / count, end = edge( angle );
		const float lengths[ rings ] = { end * 0.80f * scale, ( end - softness ) * scale, end * scale, far_away + end * scale };
		for ( int k = 0; k < rings; ++k )
		{
			list->PrimWriteVtx( ImVec2( center.x + std::cos( angle ) * lengths[ k ], center.y + std::sin( angle ) * lengths[ k ] ), uv, colors[ k ] );
		}
	}
}

} // namespace blue_sky::binocular_view
