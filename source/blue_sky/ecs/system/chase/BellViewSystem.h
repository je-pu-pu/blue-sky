#pragma once

#include <blue_sky/ecs/component/chase/BellComponent.h>

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>

namespace blue_sky::ecs
{

/// 鐘の音の波が届いたとき、視界をふるわせる。視野と傾きは、ほかの System が決めた値に足す（その後に動く）
class BellViewSystem : public core::ecs::System< BellComponent, core::ecs::TransformComponent >
{
public:
	void update() override;

}; // class BellViewSystem

} // namespace blue_sky::ecs
