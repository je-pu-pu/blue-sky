#include "CatchSystem.h"

#include <Scene/ChasePresence.h>
#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void CatchSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& run = game.run;
	auto& enemies = game.enemies;

	for ( auto& enemy : enemies )
	{
		if ( enemy.perception.downed || enemy.alert.state != ai::AlertState::Alarmed || ! can_catch( game, enemy ) ) { enemy.pursuit.reach_timer = 0.f; continue; }

		// 腕を伸ばす。後ろからでも音で分かり、すぐに走り出せば逃げられる
		if ( enemy.pursuit.reach_timer <= 0.f ) { sound_request::play_at( enemy.entity, enemy.voice.get_sound_name( "reach" ).c_str(), enemy.transform.transform.get_position() + Vector( 0.f, 1.f, 0.f ) ); }
		enemy.pursuit.reach_timer += time_manager_->get_delta_time();
		if ( enemy.pursuit.reach_timer < chase_presence::reach_time ) { continue; }

		run.attacker = enemy.index;
		chase::fail_run( game );
		return;
	}
}

bool CatchSystem::can_catch( const chase::Game& game, const chase::Enemy& enemy ) const
{
	auto& player = game.player;

	if ( player.hiding.phase == HidingComponent::Phase::Inside ) { return false; }    // 隠れている間は HidingSystem が決める

	constexpr float catch_radius = 1.3f, catch_height = 1.5f;

	const Vector from = enemy.transform.transform.get_position() + Vector( 0.f, 1.f, 0.f );
	const Vector to   = player.get_chest();
	const Vector d    = to - from;

	if ( std::hypot( d.x(), d.z() ) > catch_radius || std::abs( d.y() ) > catch_height ) { return false; }

	// 薄い壁の向こうからは捕まらない。低い壁なら、上から手が届く
	const Vector ppos = player.get_position();
	return chase::is_open_to_player( * physics_manager_, player, from, to ) || chase::is_open_to_player( * physics_manager_, player, from + Vector( 0.f, 0.6f, 0.f ), ppos + Vector( 0.f, player.posture.is_crouched ? 0.85f : 1.45f, 0.f ) );
}

} // namespace blue_sky::ecs
