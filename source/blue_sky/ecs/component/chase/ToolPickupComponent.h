#pragma once

#include <blue_sky/ecs/component/chase/ChaseInputComponent.h>

#include <core/ecs/Component.h>
#include <core/ecs/type.h>
#include <core/math/Vector.h>

#include <vector>

namespace blue_sky::ecs
{

/// 落ちている道具。拾うと、その道具の残りが増える
struct ToolPickupComponent : public core::ecs::Component
{
	ChaseItem item = ChaseItem::Slingshot;			///< 増える道具（Slingshot なら石）
	int  count = 3;									///< 増える数

	bool is_taken = false;
	core::math::Vector home;
	std::vector< core::ecs::EntityId > extras;		///< いっしょに置かれた物の見た目（積まれた石・傘の柄）
	std::vector< core::math::Vector > extra_homes;	///< その位置（同順）
};

} // namespace blue_sky::ecs
