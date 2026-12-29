#include "ChaseRunSystem.h"

#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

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
	if ( run.alarm_hold_timer > 0.f ) { run.alarm_hold_timer -= dt; }
}

void ChaseRunSystem::update_end( chase::Game& game ) const
{
	auto& run = game.run;
	auto& player = game.player;

	// 逃げ切ったときは、そのまま外へ歩いていける。ほかは、その場で止める
	if ( run.end != ChaseRunComponent::End::Escaped ) { chase::teleport( player, run.end_position ); }

	run.end_timer -= time_manager_->get_delta_time();
	if ( run.is_replaying && ( player.input.use || player.input.interact ) ) { run.end_timer = 0.f; }    // クリックで飛ばせる
	if ( run.end_timer > 0.f ) { return; }

	// 気づかれた瞬間を、短く見せ直す
	if ( run.end != ChaseRunComponent::End::Escaped && run.notice.is_valid && ! run.is_replaying )
	{
		begin_replay( game );
		return;
	}

	const bool is_escaped = run.end == ChaseRunComponent::End::Escaped;
	run.end = ChaseRunComponent::End::None;
	chase::reset( * physics_manager_, game );
	run.fade_in_timer = 0.3f;
	run.escaped_timer = is_escaped ? 4.f : 0.f;
}

void ChaseRunSystem::begin_replay( chase::Game& game ) const
{
	auto& run = game.run;
	const auto& notice = run.notice;

	run.is_replaying = true;
	run.end_timer = ChaseRunComponent::replay_time;
	run.replay_target = notice.place + Vector( 0.f, notice.is_crouched ? 0.5f : 0.95f, 0.f );

	if ( notice.eye ) { run.replay_eye = * notice.eye; }
	else
	{
		// 音や仕掛け : 天井の下まで上がって、斜め上から見下ろす
		const Vector from = notice.place + Vector( 0.f, 1.f, 0.f );
		const Vector to = notice.place + Vector( -std::sin( notice.yaw ) * 3.f, 8.f, -std::cos( notice.yaw ) * 3.f );
		const auto hit = physics_manager_->ray_test_closest( from, to, & game.player.body.handle );
		run.replay_eye = from + ( to - from ) * ( hit.hit ? hit.fraction * 0.85f : 1.f );
	}
	sound_request::play_at( game.player.entity, notice.sound.c_str(), run.replay_target );
}

} // namespace blue_sky::ecs
