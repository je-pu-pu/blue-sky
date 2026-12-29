#pragma once

#include <core/ecs/Component.h>

namespace blue_sky::ecs
{

/// 品物から電気をもらって光っている灯（HaloComponent と一緒に付ける）。品物が盗まれると消える
struct ItemPoweredComponent : public core::ecs::Component
{
	static constexpr float fade_time = 0.7f;		///< 消える・つくまでの時間 (s)

	float power = 1.f;								///< ついているときの明るさ
	float level = 1.f;								///< いまのつき具合 (0..1)
};

} // namespace blue_sky::ecs
