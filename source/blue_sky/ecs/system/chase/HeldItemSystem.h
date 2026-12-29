#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::ecs
{

/// 手に持った物の見た目。力がたまるほど、後ろへ引く（視点が決まった後に置く）
class HeldItemSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	void update() override;

}; // class HeldItemSystem

} // namespace blue_sky::ecs
