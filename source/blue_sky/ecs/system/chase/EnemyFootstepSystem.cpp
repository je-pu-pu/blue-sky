#include "EnemyFootstepSystem.h"

#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/chase/Floor.h>

#include <blue_sky/chase/ChasePresence.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>

namespace blue_sky::ecs
{

using core::math::Vector;

void EnemyFootstepSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& enemies = game.enemies;

	for ( auto& enemy : enemies ) { update_enemy( game, enemy ); }
}

void EnemyFootstepSystem::update_enemy( const chase::Game& game, chase::Enemy& enemy ) const
{
	const float dt = time_manager_->get_delta_time();
	const Vector pos = enemy.footing.position;
	const float walked = enemy.patrol.is_airborne() ? 0.f : ( pos - enemy.footing.prev_position ).length();
	enemy.footing.step_distance += walked;
	enemy.footing.walked += walked;
	enemy.footing.walk_speed += ( ( std::min )( 1.f, walked / ( std::max )( 0.001f, dt ) / 2.f ) - enemy.footing.walk_speed ) * ( std::min )( 1.f, dt * 6.f );
	enemy.footing.prev_position = pos;
	if ( enemy.footing.step_distance >= 1.4f )
	{
		enemy.footing.step_distance = 0.f;

		// 踏んでいる床の素材で音が変わるので、見えなくても、どこを歩いているかが分かる。近いほどはっきり大きいので、近づいてくるのも分かる
		const string_t sound = string_t( "step-" ) + floor_kind::get_name( floor_kind::get_floor( game.stage, pos ) ) + ( ++enemy.footing.step_count % 2 ? "-1" : "-2" );
		sound_request::play_at_volume( enemy.entity, enemy.voice.get_sound_name( sound.c_str() ).c_str(), chase_presence::get_step_volume( ( game.player.get_position() - pos ).length() ) );
	}
}

} // namespace blue_sky::ecs
