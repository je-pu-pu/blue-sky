#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::graphics { class GraphicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 敵の体の動き : 首・灯・腕・銃。警戒の状態を、画面の印ではなく、敵自身の光と動きで示す
 *
 * 銃口の位置も、ここで決まる
 */
class RobotBodySystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	RobotBodySystem( graphics::GraphicsManager* graphics_manager, const core::TimeManager* time_manager ) : graphics_manager_( graphics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	void update_enemy( chase::Game& game, chase::Enemy& enemy ) const;

	graphics::GraphicsManager* graphics_manager_;
	const core::TimeManager* time_manager_;

}; // class RobotBodySystem

} // namespace blue_sky::ecs
