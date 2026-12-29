#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/chase/HideoutPartComponent.h>

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>

namespace blue_sky::ecs
{

/// 隠れ場所の中に目が入っている間だけ、外側を消して、内側を見せる
class HideoutViewSystem : public core::ecs::System< HideoutPartComponent, core::ecs::TransformComponent >
{
public:
	void update() override;

}; // class HideoutViewSystem

} // namespace blue_sky::ecs
