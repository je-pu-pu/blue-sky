#include "PlayerSpeedSystem.h"

#include <Scene/ChaseLean.h>
#include <Scene/ChaseRun.h>

#include <core/ecs/EntityManager.h>

#include <cmath>

namespace blue_sky::ecs
{

void PlayerSpeedSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& player = game.player;

	constexpr float slow_rate = 0.8f;    // 続けて撃たれて足が鈍っている間（2.4m/s）

	const auto& posture = player.posture;
	float rate = 1.f;
	if ( player.health.slow_timer > 0.f ) { rate *= slow_rate; }
	if ( posture.is_on_plank )            { rate *= 0.6f; }    // 落ちないようにゆっくり
	rate *= 1.f - ( 1.f - chase_lean::speed_rate ) * std::abs( posture.lean );
	if ( posture.is_crouched )            { rate *= chase_run::crouch_speed / chase_run::walk_speed; }
	if ( player.tool.is_looking )         { rate *= 0.4f; }    // 双眼鏡をのぞいている
	player.fps.move_speed = chase_run::walk_speed * rate;
}

} // namespace blue_sky::ecs
