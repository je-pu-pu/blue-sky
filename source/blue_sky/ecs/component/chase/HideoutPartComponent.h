#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

#include <cstddef>

namespace blue_sky::ecs
{

/// 隠れ場所の見た目の一部。外から見る形と、中から見る形を、目の位置で入れ替える（当たりは変わらない）
struct HideoutPartComponent : public core::ecs::Component
{
	std::size_t hideout = 0;			///< ChaseStageComponent::hideouts の番号
	bool is_interior = false;			///< 中から見る形か
	core::math::Vector scale;			///< 見せているときの大きさ
};

} // namespace blue_sky::ecs
