#include "PlayerViewSystem.h"

#include <Scene/ChaseLean.h>
#include <Scene/ChaseStageLayout.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void PlayerViewSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& stage = game.stage;
	auto& run = game.run;
	auto& player = game.player;
	auto& enemies = game.enemies;

	const float dt = time_manager_->get_delta_time();
	const Vector ppos = player.get_position();
	const bool is_inside = player.hiding.phase == HidingComponent::Phase::Entering || player.hiding.phase == HidingComponent::Phase::Inside;

	Vector eye = ppos + Vector( 0.f, run.end == ChaseRunComponent::End::Down ? 0.35f : player.posture.get_eye_height(), 0.f );
	if ( is_inside )
	{
		const auto& h = stage.hideouts[ player.hiding.hideout ];
		eye = Vector( ( h.rect.min_x + h.rect.max_x ) * 0.5f, h.floor + h.eye_height, ( h.rect.min_z + h.rect.max_z ) * 0.5f );
	}
	else
	{
		eye += chase_lean::offset( player.posture.lean, player.fps.yaw );
	}

	if ( player.view.timer > 0.f )
	{
		player.view.timer = ( std::max )( 0.f, player.view.timer - dt );
		const float x = 1.f - player.view.timer / player.view.time;
		const float t = x * x * ( 3.f - 2.f * x );
		eye = player.view.from + ( eye - player.view.from ) * t;

		// 向き : 隠れるときは外、捕まったときは敵の方へ、近い回り方で向ける
		float goal = 0.f;
		bool turns = false;
		if ( player.hiding.phase == HidingComponent::Phase::Entering )
		{
			const auto& h = stage.hideouts[ player.hiding.hideout ];
			goal = std::atan2( h.exit.x - ( h.rect.min_x + h.rect.max_x ) * 0.5f, h.exit.z - ( h.rect.min_z + h.rect.max_z ) * 0.5f );
			turns = true;
		}
		else if ( run.end == ChaseRunComponent::End::Caught || run.end == ChaseRunComponent::End::Down )
		{
			const Vector to = enemies[ run.attacker ].transform.transform.get_position() - ppos;
			goal = std::atan2( to.x(), to.z() );
			turns = true;
		}
		if ( turns )
		{
			player.fps.yaw   = player.view.from_yaw + std::remainder( goal - player.view.from_yaw, 6.2831853f ) * t;
			player.fps.pitch = player.view.from_pitch * ( 1.f - t );
		}
	}

	if ( player.hiding.phase == HidingComponent::Phase::Inside && stage.hideouts[ player.hiding.hideout ].has_lid ) { player.fps.pitch = ( std::max )( 0.f, player.fps.pitch ); }    // ふたがあるので、上は向けない

	// 見せ直し : 気づかれた瞬間を、敵の目（または上）から見る。だんだん寄る
	if ( run.is_replaying )
	{
		const Vector to = run.replay_target - run.replay_eye;
		const float t = std::clamp( ( 1.f - run.end_timer / ChaseRunComponent::replay_time ) * 1.8f, 0.f, 1.f );
		const float near_fov = std::clamp( std::atan( 1.9f / ( std::max )( 0.5f, to.length() ) ) * 2.f * 57.2958f, 16.f, 75.f );
		player.camera.fov = 80.f + ( near_fov - 80.f ) * t * t * ( 3.f - 2.f * t );
		player.fps.yaw = std::atan2( to.x(), to.z() );
		player.fps.pitch = - std::atan2( to.y(), std::hypot( to.x(), to.z() ) );
		player.fps.roll = 0.f;
		eye = run.replay_eye;
	}

	player.camera.eye_offset = eye - ppos;

	// 覆い : 視点が中へ入りかけてから閉じ、出るときはすぐ開く
	const bool closes = player.hiding.phase == HidingComponent::Phase::Inside || ( player.hiding.phase == HidingComponent::Phase::Entering && player.view.timer < player.view.time * 0.5f );
	player.hiding.shutter = std::clamp( player.hiding.shutter + ( closes ? dt : -dt ) / 0.2f, 0.f, 1.f );
}

} // namespace blue_sky::ecs
