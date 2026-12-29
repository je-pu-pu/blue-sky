#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 目の位置と向き : 覗き込み・隠れ場所の中・倒れたとき。大きく動くときは、なめらかにつなぐ
 */
class PlayerViewSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit PlayerViewSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	const core::TimeManager* time_manager_;

}; // class PlayerViewSystem

} // namespace blue_sky::ecs
