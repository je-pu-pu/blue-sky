#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::ecs
{

/**
 * 仕掛け（赤い光・赤い床）: 触れると警報が鳴る。鳴った後は切れて、見えなくなる
 */
class TrapSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	void update() override;

}; // class TrapSystem

} // namespace blue_sky::ecs
