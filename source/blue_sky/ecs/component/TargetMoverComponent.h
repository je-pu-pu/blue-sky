#pragma once

#include <core/ecs/Component.h>
#include <core/type.h>

namespace blue_sky::ecs
{

/**
 * 目標地点・目標の向きへ動かせる物体の印（MoveToTargetSystem の対象）
 *
 * 目標そのものは TargetLocationComponent・TargetDirectionComponent が持つ
 */
struct TargetMoverComponent : public core::ecs::Component
{

};

} // namespace blue_sky::ecs
