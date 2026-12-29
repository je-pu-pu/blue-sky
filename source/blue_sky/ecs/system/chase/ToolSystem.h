#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 道具 : 選ぶ・投げる・落ちた所で効く（花火・煙玉）・傘を開く
 *
 * 双眼鏡は視野を変えるので BinocularsSystem
 */
class ToolSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	ToolSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	void select( chase::Game& game ) const;    ///< ホイールと数字キーで替える
	void throw_item( chase::Game& game ) const;    ///< 投げてから落ちるまで
	void update_firework( chase::Game& game ) const;    ///< 音で敵をそらす
	void update_smoke( chase::Game& game ) const;    ///< 敵の視線を遮る
	void update_umbrella( chase::Game& game ) const;    ///< 落ちる間、押している間だけ開く（落ちる速さは FpsPlayerControlSystem）

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class ToolSystem

} // namespace blue_sky::ecs
