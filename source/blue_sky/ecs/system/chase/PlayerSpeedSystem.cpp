#include "PlayerSpeedSystem.h"

#include <blue_sky/chase/ChaseLean.h>
#include <blue_sky/chase/ChaseRun.h>

#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

void PlayerSpeedSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& player = game.player;

	const auto& posture = player.posture;
	float rate = 1.f;
	if ( posture.is_on_plank )            { rate *= 0.6f; }    // 落ちないようにゆっくり
	rate *= 1.f - ( 1.f - chase_lean::speed_rate ) * std::abs( posture.lean );
	if ( player.tool.is_looking )         { rate *= 0.4f; }    // 双眼鏡をのぞいている

	// 姿勢とけがは、遅い方で決まる
	const auto wound = player.health.get_wound();
	float speed = wound == HealthComponent::Wound::Deep ? chase_run::deep_speed : wound == HealthComponent::Wound::Hurt ? chase_run::hurt_speed : chase_run::walk_speed;
	if ( posture.is_crouched ) { speed = ( std::min )( speed, chase_run::crouch_speed ); }
	player.fps.move_speed = speed * rate;

	// 走り続けるほど速い。品物を持つと重いので、いちばん速いときの速さが少し落ちる
	player.fps.sprint_multiplier = posture.stamina.get_speed( game.run.has_item ? chase_run::loaded_speed : chase_run::run_speed ) / chase_run::walk_speed;
}

} // namespace blue_sky::ecs
