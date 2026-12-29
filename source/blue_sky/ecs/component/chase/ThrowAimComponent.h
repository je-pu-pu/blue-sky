#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

#include <cstddef>
#include <optional>

namespace blue_sky::ecs
{

/// 投げる物を持って狙っている所。落ちる所を、やわらかい光で示す（飛ぶ道は見せない）
struct ThrowAimComponent : public core::ecs::Component
{
	float glow = 0.f;							///< 落ちる所の光の強さ (0..1)
	core::math::Vector place;					///< 光の中心
	float clock = 0.f;

	std::optional< std::size_t > target;		///< 石が背中のスイッチに当たるなら、その敵（スイッチが明るく光る）
};

} // namespace blue_sky::ecs
