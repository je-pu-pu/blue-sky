#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::ecs
{

/**
 * 自分の歩く速さ : けが・板の上・覗く・しゃがむ・双眼鏡で遅くなる（走るのは PostureSystem）
 */
class PlayerSpeedSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	void update() override;

}; // class PlayerSpeedSystem

} // namespace blue_sky::ecs
