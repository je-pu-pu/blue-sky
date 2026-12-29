#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

#include <cstddef>
#include <optional>

namespace blue_sky::ecs
{

/// 投げる物を持って狙っている所。落ちる所を、光る輪で示す（飛ぶ道は見せない）
struct ThrowAimComponent : public core::ecs::Component
{
	float glow = 0.f;							///< 落ちる所の光の強さ (0..1)
	core::math::Vector place;					///< 輪の中心
	core::math::Vector normal{ 0.f, 1.f, 0.f };	///< 当たる面の向き
	float radius = 0.2f;						///< 輪の半径 (m)
	float clock = 0.f;

	std::optional< std::size_t > target;		///< 石が背中のスイッチに当たるなら、その敵（スイッチが明るく光る）
	float lock = 0.f;							///< 的を捉えた具合 (0..1)。集中線が、的へ絞られる
};

} // namespace blue_sky::ecs
