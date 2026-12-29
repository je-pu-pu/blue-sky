#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

#include <cstddef>

namespace blue_sky::ecs
{

/// 隠れ場所の見た目の一部。外から見る形と、中から見る形を、目の位置で入れ替える（当たりは変わらない）
struct HideoutPartComponent : public core::ecs::Component
{
	std::size_t hideout = 0;			///< ChaseStageComponent::hideouts の番号（中から見る形なら、hideout_interiors の値）
	bool is_interior = false;			///< 中から見る形か（同じ形の隠れ場所で使い回し、入った所へ動かす）
	core::math::Vector offset;			///< 中から見る形の、隠れ場所の床の真ん中からの位置
	core::math::Vector scale;			///< 見せているときの大きさ
};

} // namespace blue_sky::ecs
