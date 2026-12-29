#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core::physics { class PhysicsManager; }

namespace blue_sky::ecs
{

/**
 * 捕まる判定 : 見つけて追ってくる敵が、手の届く所まで来たら捕まる
 */
class CatchSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit CatchSystem( core::physics::PhysicsManager* physics_manager ) : physics_manager_( physics_manager ) { }

	void update() override;

private:
	bool can_catch( const chase::Game& game, const chase::Enemy& enemy ) const;    ///< 手が届くか（壁越し・高さの違う所は届かない）

	core::physics::PhysicsManager* physics_manager_;

}; // class CatchSystem

} // namespace blue_sky::ecs
