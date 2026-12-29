#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 高い所から落ちたけが。段ボールの束に落ちたら、けがをせず、そのまま隠れる
 */
class FallDamageSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit FallDamageSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	const core::TimeManager* time_manager_;

}; // class FallDamageSystem

} // namespace blue_sky::ecs
