#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/PerceivableComponent.h>
#include <blue_sky/ecs/component/chase/BellComponent.h>

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/// 鐘 : 飛んできた空き缶や石が当たると、鳴って揺れる
class BellSystem : public core::ecs::System< BellComponent, core::ecs::TransformComponent, PerceivableComponent >
{
public:
	explicit BellSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	/// flying の物が from から to へ動く間に bell に当たれば、鳴らす。当たったら true
	bool strike( BellComponent& bell, core::ecs::Entity* entity, const core::math::Vector& center, const core::math::Vector& from, const core::math::Vector& to ) const;

	const core::TimeManager* time_manager_;
};

} // namespace blue_sky::ecs
