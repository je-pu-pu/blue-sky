#pragma once

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>
#include <blue_sky/ecs/component/PhysicsBodyComponent.h>

namespace blue_sky::ecs
{

/**
 * 物理を進めた後に、本編の物体の剛体の位置と回転を、位置の正（TransformComponent）へ写す
 *
 * 逆向き（位置を変えたときに剛体へ送る）は EntityObject が行う。計算はどちらも object_body::read_transform・write_transform
 */
class PhysicsSyncSystem : public core::ecs::System< core::ecs::TransformComponent, PhysicsBodyComponent >
{
public:
	void update() override;
};

} // namespace blue_sky::ecs
