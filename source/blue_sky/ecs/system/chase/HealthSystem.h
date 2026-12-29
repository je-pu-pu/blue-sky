#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 体力 : 狙われていない間は少しずつ戻る。無くなると倒れる
 */
class HealthSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit HealthSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	const core::TimeManager* time_manager_;

}; // class HealthSystem

} // namespace blue_sky::ecs
