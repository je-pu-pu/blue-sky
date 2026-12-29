#include "HealthSystem.h"

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>

namespace blue_sky::ecs
{

void HealthSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& player = game.player;
	auto& enemies = game.enemies;

	const bool is_targeted = std::any_of( enemies.begin(), enemies.end(), [] ( const chase::Enemy& e ) { return e.gun.is_aiming; } );
	if ( ! is_targeted && player.health.hurt_timer <= 0.f )
	{
		player.health.hp = ( std::min )( player.health.max, player.health.hp + HealthComponent::recover_rate * time_manager_->get_delta_time() );
	}

	if ( player.health.hp <= 0.f )
	{
		player.health.is_shot_down = true;    // 落ちて倒れたときは、FallDamageSystem がもう終えている
		chase::fail_run( game );
	}
}

} // namespace blue_sky::ecs
