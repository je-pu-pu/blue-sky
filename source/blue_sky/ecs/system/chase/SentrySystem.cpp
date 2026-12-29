#include "SentrySystem.h"

#include <Scene/ChaseStageLayout.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void SentrySystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& enemies = game.enemies;

	for ( auto& enemy : enemies )
	{
		if ( enemy.sentry ) { update_enemy( game, enemy ); }
	}
}

void SentrySystem::update_enemy( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& run = game.run;

	const auto state = enemy.alert.state;
	const float dt = time_manager_->get_delta_time();

	// ふだんは 14m 先まで。警戒している間は遠くまで見る
	const bool is_alert = state == ai::AlertState::Searching || state == ai::AlertState::Alarmed;
	enemy.perception.cone.view_distance = is_alert ? 20.f : 14.f;
	enemy.perception.cone.horizontal_half_fov = enemy.sentry->distracted_timer > 0.f ? 0.7854f : enemy.sentry->view_half_angle;

	if ( enemy.is_gatekeeper() ) { keep_attention( enemy, dt ); }

	// 見つけた相手（赤い灯の間）は、どこにいても追う。別の屋根なら板を渡るか跳び移り、地上なら飛び降りる。もう 1 体に知らされただけなら、屋根から見張る。探し終えたら、持ち場の屋根へ歩いて戻る（歩くのは PatrolSystem）
	{
		const Vector p = enemy.transform.transform.get_position();
		const bool is_home = std::abs( p.y() - enemy.sentry->posts.front().position.y ) < 1.f && enemy.sentry->area.contains( p.x(), p.z(), 0.3f );
		const bool pursues = ! enemy.is_gatekeeper() && is_alert && enemy.pursuit.since_detected < 100.f && ( enemy.pursuit.known_position.y() > 2.f || enemy.pursuit.was_chasing || state == ai::AlertState::Alarmed ) && enemy.pursuit.is_reachable;
		if ( enemy.patrol.is_airborne() ) { return; }
		if ( pursues || ! is_home )
		{
			const auto& post = enemy.sentry->posts[ enemy.sentry->post ].position;
			if ( enemy.patrol.is_stationed ) { enemy.patrol.path.clear(); enemy.patrol.waypoints = { Vector( post.x, post.y, post.z ) }; enemy.patrol.current = 0; }
			enemy.patrol.is_stationed = false;
			return;
		}
		enemy.patrol.is_stationed = true;
	}

	if ( enemy.perception.downed || enemy.gun.is_aiming || run.alarm_hold_timer > 0.f || enemy.gun.shot_hold_timer > 0.f ) { return; }

	Vector position = enemy.transform.transform.get_position();
	const Vector forward = enemy.transform.transform.forward();
	float yaw = std::atan2( forward.x(), forward.z() );
	float goal_yaw = yaw, turn_speed = 2.f;

	auto walk = [&] ( const Vector& goal, float speed )
	{
		Vector to = goal - position;
		to.set_y( 0.f );
		const float length = to.length();
		if ( length < 0.05f ) { return false; }

		// 煙突には入らない（x と z を別々に進めて、横へすべる）
		const Vector step = to * ( ( std::min )( 1.f, speed * dt / length ) );
		auto is_free = [&] ( const Vector& p ) { return ! physics_manager_->ray_test( position + Vector( 0.f, 0.8f, 0.f ), p + ( p - position ) * ( 0.4f / ( std::max )( 0.001f, ( p - position ).length() ) ) + Vector( 0.f, 0.8f, 0.f ) ); };
		if ( const Vector p = position + Vector( step.x(), 0.f, 0.f ); std::abs( step.x() ) > 1e-4f && is_free( p ) ) { position = p; }
		if ( const Vector p = position + Vector( 0.f, 0.f, step.z() ); std::abs( step.z() ) > 1e-4f && is_free( p ) ) { position = p; }
		return true;
	};

	if ( state == ai::AlertState::Unaware )
	{
		const auto& post = enemy.sentry->posts[ enemy.sentry->post ];
		const Vector goal( post.position.x, post.position.y, post.position.z );
		if ( walk( goal, 1.8f ) )
		{
			goal_yaw = std::atan2( goal.x() - position.x(), goal.z() - position.z() );
		}
		else
		{
			enemy.sentry->post_timer += dt;
			goal_yaw = post.yaw + ( enemy.is_gatekeeper() ? 0.f : 0.35f * std::sin( enemy.sentry->post_timer * 1.3f ) );    // 門番は、体を揺らさない（いつ見ていないかが、はっきり分かるように）
			if ( enemy.sentry->post_timer >= post.stay ) { enemy.sentry->post = ( enemy.sentry->post + 1 ) % enemy.sentry->posts.size(); enemy.sentry->post_timer = 0.f; }
		}
	}
	else
	{
		// 気づいた方を向き、そちらの屋根の端まで寄る。見失うと、左右を見回して探す
		const Vector target = enemy.perception.last_seen_position;
		goal_yaw = std::atan2( target.x() - position.x(), target.z() - position.z() );
		turn_speed = 5.f;
		if ( is_alert )
		{
			if ( enemy.is_gatekeeper() )
			{
				if ( enemy.pursuit.since_detected > 1.5f ) { goal_yaw = enemy.sentry->posts[ enemy.sentry->post ].yaw; }    // 見えなくなったら、すぐに元の見張りへ戻る
			}
			else if ( enemy.pursuit.since_detected > 1.f ) { goal_yaw += 0.7f * std::sin( enemy.pursuit.since_detected * 1.6f ); }
			if ( ! enemy.is_gatekeeper() && ! enemy.perception.target_visible ) { walk( Vector( std::clamp( target.x(), enemy.sentry->area.min_x, enemy.sentry->area.max_x ), position.y(), std::clamp( target.z(), enemy.sentry->area.min_z, enemy.sentry->area.max_z ) ), 2.5f ); }
		}
	}

	yaw += std::clamp( std::remainder( goal_yaw - yaw, 6.2831853f ), -turn_speed * dt, turn_speed * dt );
	core::math::Quaternion q;
	q.set_yaw_pitch_roll( yaw, 0.f, 0.f );
	enemy.transform.transform.set_rotation( q );
	enemy.transform.transform.set_position( position );
}

void SentrySystem::keep_attention( chase::Enemy& enemy, float dt ) const
{
	auto& timer = enemy.sentry->distracted_timer;
	if ( timer <= 0.f ) { return; }

	timer -= dt;
	if ( enemy.alert.state == ai::AlertState::Alarmed || enemy.perception.downed ) { timer = 0.f; }
	else if ( timer > 0.f )
	{
		// 目をそらしている間は、あやしんだまま、音のした方を見続ける
		if ( ! enemy.perception.target_visible ) { enemy.alert.awareness = 0.5f; }
	}
	else { enemy.alert.awareness = 0.f; }
}

} // namespace blue_sky::ecs
