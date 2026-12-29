#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 双眼鏡 : 目に当てる・下ろす・倍率を変える。視野と、視点を回す速さを決める
 */
class BinocularsSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit BinocularsSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	const core::TimeManager* time_manager_;

}; // class BinocularsSystem

} // namespace blue_sky::ecs
