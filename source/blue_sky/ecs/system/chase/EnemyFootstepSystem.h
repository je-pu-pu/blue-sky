#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 敵の足音。進んだ距離で鳴らすので、速く追ってくるほど間隔が詰まる
 */
class EnemyFootstepSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit EnemyFootstepSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	void update_enemy( const chase::Game& game, chase::Enemy& enemy ) const;

	const core::TimeManager* time_manager_;

}; // class EnemyFootstepSystem

} // namespace blue_sky::ecs
