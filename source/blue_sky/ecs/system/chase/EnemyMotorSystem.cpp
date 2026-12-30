#include "EnemyMotorSystem.h"

#include <blue_sky/ecs/SoundRequest.h>

#include <core/ecs/EntityManager.h>

namespace blue_sky::ecs
{

using core::math::Vector;

void EnemyMotorSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;

	for ( auto& enemy : game.enemies )
	{
		const Vector chest = enemy.footing.position + Vector( 0.f, 1.f, 0.f );
		const float distance = ( game.player.get_position() - enemy.footing.position ).length();
		const bool is_chasing = enemy.alert.state == ai::AlertState::Alarmed && ! enemy.sentry;    // 追ってくる音は、EnemyVoiceSystem が鳴らしはじめ、止める
		const bool is_active = game.is_playing() && ! enemy.perception.downed;

		if ( is_active && is_chasing ) { sound_request::keep( enemy.entity, enemy.voice.get_sound_name( "chasing" ).c_str(), chest, 1.f ); }

		const bool is_humming = is_active && ! is_chasing && distance < hum_reach_;    // 聞こえない所では、鳴らさない
		if ( is_humming )                  { sound_request::keep( enemy.entity, enemy.voice.get_sound_name( "hum" ).c_str(), chest, 0.85f ); }
		else if ( enemy.voice.is_humming ) { sound_request::stop( enemy.entity, enemy.voice.get_sound_name( "hum" ).c_str() ); }
		enemy.voice.is_humming = is_humming;
	}
}

} // namespace blue_sky::ecs
