#include "ChaseRunSystem.h"

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

namespace blue_sky::ecs
{

void ChaseRunSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& run = game.run;

	const float dt = time_manager_->get_delta_time();
	if ( run.fade_in_timer > 0.f ) { run.fade_in_timer -= dt; }

	if ( ! game.is_playing() ) { update_end( game ); return; }

	if ( run.escaped_timer > 0.f )    { run.escaped_timer -= dt; }
	if ( run.caught_timer > 0.f )     { run.caught_timer -= dt; }
	if ( run.alarm_hold_timer > 0.f ) { run.alarm_hold_timer -= dt; }
}

void ChaseRunSystem::update_end( chase::Game& game ) const
{
	auto& run = game.run;
	auto& player = game.player;

	// 逃げ切ったときは、そのまま外へ歩いていける。ほかは、その場で止める
	if ( run.end != ChaseRunComponent::End::Escaped ) { chase::teleport( player, run.end_position ); }

	run.end_timer -= time_manager_->get_delta_time();
	if ( run.end_timer > 0.f ) { return; }

	const bool is_escaped = run.end == ChaseRunComponent::End::Escaped;
	run.end = ChaseRunComponent::End::None;
	chase::reset( * physics_manager_, game );
	run.fade_in_timer = 0.3f;
	run.escaped_timer = is_escaped ? 4.f : 0.f;
	run.caught_timer  = is_escaped ? 0.f : 4.f;
}

} // namespace blue_sky::ecs
