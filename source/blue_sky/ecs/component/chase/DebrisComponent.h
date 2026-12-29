#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

namespace blue_sky::ecs
{

/// 飛び散って、床で止まる小さなかけら（見た目だけ）
struct DebrisComponent : public core::ecs::Component
{
	core::math::Vector velocity;
	float angle = 0.f, yaw = 0.f;
	float spin = 0.f;						///< 回る速さ (rad/s)
	bool  is_moving = false;
};

} // namespace blue_sky::ecs
