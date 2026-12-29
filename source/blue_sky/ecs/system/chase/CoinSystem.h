#pragma once

#include <blue_sky/ecs/component/HaloComponent.h>
#include <blue_sky/ecs/component/chase/CoinComponent.h>

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/// 硬貨を回し、近づいたら拾って手元へ飛ばす。続けて拾うほど、音が高くなる
class CoinSystem : public core::ecs::System< CoinComponent, core::ecs::TransformComponent, HaloComponent >
{
public:
	explicit CoinSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	const core::TimeManager* time_manager_;

}; // class CoinSystem

} // namespace blue_sky::ecs
