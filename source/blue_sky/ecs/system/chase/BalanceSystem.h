#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/chase/BalanceComponent.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/// 高い所の細い渡り道 : 足場と体が揺れ、ときどき風に横から押される。しゃがむと、ほとんど流されない
class BalanceSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit BalanceSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) {}

	void update() override;

private:
	const core::TimeManager* time_manager_;

}; // class BalanceSystem

} // namespace blue_sky::ecs
