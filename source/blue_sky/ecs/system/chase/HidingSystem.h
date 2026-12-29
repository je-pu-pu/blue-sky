#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 隠れ場所への出入りと、入る所を見られていて引き出されるところ
 *
 * 入りはじめる・出はじめるのは InteractSystem と FallDamageSystem（段ボールへ落ちたとき）
 */
class HidingSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit HidingSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	const core::TimeManager* time_manager_;

}; // class HidingSystem

} // namespace blue_sky::ecs
