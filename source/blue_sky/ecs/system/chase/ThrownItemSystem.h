#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/chase/ThrownItemComponent.h>

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 投げた花火・煙玉・石が、飛んで落ちてから効くまで
 *
 * 花火は落ちた所から走り回って鳴り、煙玉は煙で視線を遮り、石はロボットの背中のスイッチを押す（外すと、音と飛んできた向きで気づかれる）
 */
class ThrownItemSystem : public core::ecs::System< ThrownItemComponent, core::ecs::TransformComponent, PerceivableComponent >
{
public:
	ThrownItemSystem( const core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	struct Item
	{
		core::ecs::Entity* entity;
		ThrownItemComponent& state;
		core::ecs::TransformComponent& transform;
		PerceivableComponent& perceivable;
	};

	void fly( chase::Game& game, Item& item ) const;
	bool hit_enemy( chase::Game& game, Item& item, const core::math::Vector& from, const core::math::Vector& to ) const;
	void begin_firework( chase::Game& game, Item& item ) const;
	void run_firework( chase::Game& game, Item& item ) const;		///< 床の上を、くねくねと走り回る
	void begin_smoke( chase::Game& game, Item& item ) const;
	void update_smoke( chase::Game& game ) const;
	void rest( Item& item ) const;

	const core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class ThrownItemSystem

} // namespace blue_sky::ecs
