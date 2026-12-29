#include "HealthTimerSystem.h"

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>

namespace blue_sky::ecs
{

void HealthTimerSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& player = game.player;

	const float dt = time_manager_->get_delta_time();
	if ( player.health.hurt_timer > 0.f )      { player.health.hurt_timer -= dt; }

	if ( player.health.hit_flash > 0.f )  { player.health.hit_flash -= dt; }
	if ( player.health.miss_flash > 0.f ) { player.health.miss_flash -= dt; }
	if ( player.health.slow_timer > 0.f ) { player.health.slow_timer -= dt; }
}

} // namespace blue_sky::ecs
