#pragma once

#include <core/ecs/Component.h>
#include <core/ecs/type.h>
#include <core/math/Vector.h>

#include <vector>

namespace blue_sky::ecs
{

/// 落ちている石（ひと山）。拾うと、パチンコの玉になる
struct StoneComponent : public core::ecs::Component
{
	static constexpr int count = 3;					///< ひと山で拾える数

	bool is_taken = false;
	core::math::Vector home;
	std::vector< core::ecs::EntityId > extras;		///< いっしょに積まれた石の見た目
	std::vector< core::math::Vector > extra_homes;	///< その位置（同順）
};

} // namespace blue_sky::ecs
