#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * けがの影響（足の鈍り・画面の演出・体力が戻りはじめるまで）の残り時間を減らす
 *
 * けがをさせる System（GunSystem）より前
 */
class HealthTimerSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit HealthTimerSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	const core::TimeManager* time_manager_;

}; // class HealthTimerSystem

} // namespace blue_sky::ecs
