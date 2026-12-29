#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::graphics { class GraphicsManager; }
namespace core::physics { class PhysicsManager; }

namespace blue_sky::ecs
{

/**
 * 敵の光を描く : 灯のにじみ・銃の照準の光・弾の筋・銃口の火
 *
 * 画面に重ねて描くので、壁の向こうの光は自分で隠す
 */
class RobotLightSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	RobotLightSystem( graphics::GraphicsManager* graphics_manager, core::physics::PhysicsManager* physics_manager ) : graphics_manager_( graphics_manager ), physics_manager_( physics_manager ) { }

	bool is_render_system() const override { return true; }
	void update() override;

private:
	void draw_lamps( chase::Game& game, chase::Enemy& enemy ) const;
	void draw_gun( chase::Game& game, chase::Enemy& enemy ) const;

	graphics::GraphicsManager* graphics_manager_;
	core::physics::PhysicsManager* physics_manager_;

}; // class RobotLightSystem

} // namespace blue_sky::ecs
