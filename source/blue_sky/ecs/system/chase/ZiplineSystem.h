#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/chase/RideComponent.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/// 滑車（ジップライン）: つかまっている間、綱に沿って滑り降りる。跳ぶと手を離す
class ZiplineSystem : public core::ecs::System< RideComponent >
{
public:
	explicit ZiplineSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	const core::TimeManager* time_manager_;
};

} // namespace blue_sky::ecs
