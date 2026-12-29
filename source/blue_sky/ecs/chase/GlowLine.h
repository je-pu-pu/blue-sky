#pragma once

#include <imgui.h>

#include <vector>

/// 見ている物の輪郭と、投げる物の落ちる所に使う、光る線。同じ描き方にして、同じ種類の演出だと分かるようにする
namespace blue_sky::ecs::glow_line
{

/// 細い芯から外へ、薄く広くにじませる。strength : 0..1、unit : 画面の高さ 1080 のときの 1 画素、gold : 1 に近いほど、金色（正しく狙えている）
inline void draw( ImDrawList* list, const std::vector< ImVec2 >& points, bool is_closed, float strength, float unit, float gold = 0.f )
{
	struct Stroke { float width, alpha; };
	constexpr Stroke strokes[] = { { 26.f, 0.05f }, { 16.f, 0.08f }, { 8.f, 0.16f }, { 2.5f, 0.75f } };
	for ( const auto& s : strokes )
	{
		list->AddPolyline( points.data(), static_cast< int >( points.size() ), IM_COL32( 255, 232 - static_cast< int >( 32.f * gold ), 184 - static_cast< int >( 130.f * gold ), static_cast< int >( 255.f * s.alpha * strength ) ), is_closed ? ImDrawFlags_Closed : 0, s.width * unit );
	}
}

} // namespace blue_sky::ecs::glow_line
