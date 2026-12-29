#pragma once

#include <blue_sky/ecs/component/HaloComponent.h>
#include <blue_sky/ecs/component/chase/ItemPoweredComponent.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/// 品物が台にある間だけ、つながった灯をともす
class ItemPoweredSystem : public core::ecs::System< ItemPoweredComponent, HaloComponent >
{
public:
	explicit ItemPoweredSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	const core::TimeManager* time_manager_;

}; // class ItemPoweredSystem

} // namespace blue_sky::ecs
