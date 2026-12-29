#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

namespace blue_sky::ecs
{

/// 視点を、前の所から今の所へなめらかに動かしている間の記録
struct ViewMoveComponent : public core::ecs::Component
{
	core::math::Vector from;			///< 動かしはじめた位置（ワールド）
	float from_yaw = 0.f, from_pitch = 0.f;
	float timer = 0.f, time = 1.f;

	float fall_rush = 0.f;				///< 落ちる勢い (0..1)。風の音と、視野の広がりになる（FallViewSystem）
};

} // namespace blue_sky::ecs
