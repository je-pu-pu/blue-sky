#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 道具 : 選ぶ・傘を開く
 *
 * 投げる物は ThrowSystem、双眼鏡は視野を変えるので BinocularsSystem
 */
class ToolSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit ToolSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	void select( chase::Game& game ) const;    ///< ホイールと数字キーで替える
	void update_umbrella( chase::Game& game ) const;    ///< 落ちる間に押すと開き、着地するか、もう一度押すまで開いている（落ちる速さは FpsPlayerControlSystem が抑える）

	const core::TimeManager* time_manager_;

}; // class ToolSystem

} // namespace blue_sky::ecs
