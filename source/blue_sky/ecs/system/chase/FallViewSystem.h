#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 落ちている間の感じ : 速いほど、風の音が大きくなり、視野が広がって揺れる
 *
 * 傘を開くと遅くなるので、風も視野もおさまる。視野は BinocularsSystem が決めた値を広げる（その後に動く）
 */
class FallViewSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit FallViewSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	const core::TimeManager* time_manager_;

}; // class FallViewSystem

} // namespace blue_sky::ecs
