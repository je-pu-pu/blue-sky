#pragma once

#include <core/ecs/System.h>
#include <blue_sky/ecs/component/AnimationComponent.h>
#include <blue_sky/ecs/component/ObjectRenderComponent.h>

namespace blue_sky::ecs
{

/// 描く物体のアニメーション（AnimationComponent）を 1 フレーム進める（互いに独立なので、回す順は決めない）
class ObjectAnimationSystem : public core::ecs::System< AnimationComponent, ObjectRenderComponent >
{
public:
	void update() override;
};

} // namespace blue_sky::ecs
