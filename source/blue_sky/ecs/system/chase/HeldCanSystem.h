#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::ecs
{

/// 手に持った空き缶の見た目。力がたまるほど、腕を引く（視点が決まった後に置く）
class HeldCanSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	void update() override;

}; // class HeldCanSystem

} // namespace blue_sky::ecs
