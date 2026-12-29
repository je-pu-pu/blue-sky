#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 町の物の動き : 門の扉が下りてくる・品物が回る・盗んだ品物が手元へ飛んでくる
 */
class StageVisualSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit StageVisualSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	const core::TimeManager* time_manager_;

}; // class StageVisualSystem

} // namespace blue_sky::ecs
