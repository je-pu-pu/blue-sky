#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::ecs
{

/**
 * 働きかけられる物（見ていて、手が届く物）を決めて、FocusComponent に書く
 */
class FocusSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	void update() override;

}; // class FocusSystem

} // namespace blue_sky::ecs
