#include "EnemyPursuitSystem.h"

#include <blue_sky/chase/ChaseRun.h>
#include <blue_sky/DebugLog.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void EnemyPursuitSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& enemies = game.enemies;

	for ( auto& enemy : enemies ) { update_enemy( game, enemy ); }
}

void EnemyPursuitSystem::update_enemy( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& run = game.run;
	auto& player = game.player;

	const float dt = time_manager_->get_delta_time();
	const Vector ppos = player.get_position();
	const Vector pos = enemy.footing.position;

	// 赤い灯（見つけて追っている）の間は、連射しているとき以外は、必ず相手のいる所へ進む
	if ( enemy.alert.state == ai::AlertState::Alarmed && ! enemy.perception.downed )
	{
		// 自分で見つけた相手は、物陰に入られても、しばらくは追うのをやめない
		if ( enemy.pursuit.has_sensed && enemy.pursuit.since_detected < PursuitComponent::chase_memory )
		{
			enemy.alert.awareness = ( std::max )( enemy.alert.awareness, 0.8f );
			if ( enemy.pursuit.since_detected < PursuitComponent::guess_time && player.hiding.phase == HidingComponent::Phase::None )
			{
				enemy.pursuit.known_position = ppos;
				if ( const auto floor = chase::find_floor( * physics_manager_, player, ppos + Vector( 0.f, 0.3f, 0.f ), 8.f ) ) { enemy.pursuit.known_position.set_y( * floor ); }
			}
		}

		if ( enemy.pursuit.is_reachable && enemy.pursuit.since_detected < 100.f ) { enemy.perception.last_seen_position = enemy.pursuit.climb_goal.value_or( enemy.pursuit.known_position ); }
		lead_enemy( game, enemy );

		if ( ( pos - enemy.pursuit.stall_position ).length() > 0.6f || enemy.gun.is_shooting || run.alarm_hold_timer > 0.f )
		{
			enemy.pursuit.stall_position = pos;
			enemy.pursuit.stall_time = 0.f;
			enemy.pursuit.is_stall_logged = false;
		}
		enemy.pursuit.stall_time += dt;

		// 構えては見失うのを繰り返して進めないなら、しばらく構えずに詰め寄る
		if ( enemy.pursuit.stall_time > 2.2f && ! enemy.gun.is_shooting && enemy.gun.no_aim_timer <= 0.f ) { enemy.gun.no_aim_timer = 1.5f; }

		// 最後に見た所へ着いたのに見えないなら、赤いまま立っていないで、探しはじめる
		const Vector to_goal = enemy.perception.last_seen_position - pos;
		const bool is_there = std::hypot( to_goal.x(), to_goal.z() ) < 1.f && std::abs( to_goal.y() ) < 1.9f;
		if ( enemy.pursuit.since_detected > ( enemy.pursuit.has_sensed ? PursuitComponent::guess_time + 0.4f : 0.3f ) && ( is_there || enemy.pursuit.stall_time > 2.f ) && ! ( player.hiding.is_seen && player.hiding.phase != HidingComponent::Phase::None ) )
		{
			enemy.alert.awareness = ( std::min )( enemy.alert.awareness, 0.69f );
			enemy.alert.state = ai::AlertState::Searching;
		}

		if ( enemy.pursuit.stall_time > 2.5f && ! enemy.is_gatekeeper() && ! enemy.pursuit.is_stall_logged )
		{
			enemy.pursuit.is_stall_logged = true;
			char text[ 400 ];
			sprintf_s( text, "[追いかけっこ] 赤い敵が進んでいない : %s　敵 %.1f, %.1f, %.1f　自分 %.1f, %.1f, %.1f　向かう所 %.1f, %.1f, %.1f　行ける %d　見える %d　速さ %.1f　構え %.1f　撃った後 %.1f　道 %zu/%zu　持ち場 %d　落下 %d　隠れ %d",
				enemy.is_gatekeeper() ? "門番" : enemy.is_lookout() ? "見張り" : "路地", pos.x(), pos.y(), pos.z(), ppos.x(), ppos.y(), ppos.z(), enemy.perception.last_seen_position.x(), enemy.perception.last_seen_position.y(), enemy.perception.last_seen_position.z(),
				enemy.pursuit.is_reachable, enemy.perception.target_visible, enemy.patrol.move_speed, enemy.gun.aim_timer, enemy.gun.shot_hold_timer, enemy.patrol.current_path_point, enemy.patrol.path.size(), enemy.patrol.is_stationed, enemy.patrol.is_airborne(), static_cast< int >( player.hiding.phase ) );
			debug_log( text );
		}
	}
	else
	{
		enemy.pursuit.stall_position = pos;
		enemy.pursuit.stall_time = 0.f;
		enemy.pursuit.is_stall_logged = false;
		if ( enemy.patrol.is_led ) { enemy.patrol.is_led = false; enemy.patrol.path.clear(); }
	}

	// プレイヤーの速さは ChaseRun.h（歩き 3m/s・走り 5m/s・品物を持つと 4.7m/s）。歩くと追いつかれ、走ると少しずつ離せる（が、足音が聞こえる）
	switch ( enemy.alert.state )
	{
	case ai::AlertState::Alarmed:   enemy.patrol.move_speed = enemy.pursuit.chase_speed; enemy.patrol.turn_speed = 8.f; break;
	case ai::AlertState::Searching: enemy.patrol.move_speed = 2.8f; enemy.patrol.turn_speed = 5.f; break;    // 用心して、ゆっくり近づく。歩き（3m/s）でも、別の所へ移れる
	default:                        enemy.patrol.move_speed = 2.2f; enemy.patrol.turn_speed = 3.f; break;
	}
	if ( enemy.gun.is_shooting ) { enemy.patrol.move_speed = 0.f; }                     // 弾が届く間は、足を止めて撃つ
	else if ( enemy.gun.shot_hold_timer > 0.f ) { enemy.patrol.move_speed = 2.6f; }    // 撃ち終えて、銃を下ろしながら追いはじめる
	if ( run.alarm_hold_timer > 0.f || enemy.footing.land_timer > 0.f ) { enemy.patrol.move_speed = 0.f; }

	// 腕を伸ばしてつかむ間は、体がめり込まないように、手前で足を止める
	if ( enemy.pursuit.reach_timer > 0.f && std::hypot( ppos.x() - pos.x(), ppos.z() - pos.z() ) < PursuitComponent::stand_off ) { enemy.patrol.move_speed = 0.f; }
}

void EnemyPursuitSystem::lead_enemy( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& player = game.player;

	const float dt  = time_manager_->get_delta_time();
	const Vector pos = enemy.transform.transform.get_position();
	Vector to = enemy.pursuit.known_position - pos;
	const float height = std::abs( to.y() );
	to.set_y( 0.f );

	const bool is_path_ended = enemy.patrol.is_led || enemy.patrol.current_path_point >= enemy.patrol.path.size();
	const bool is_wanted = enemy.pursuit.since_detected < 0.3f && ! enemy.gun.is_shooting && ! enemy.pursuit.climb_goal && ! enemy.patrol.is_airborne() && ! enemy.patrol.is_stationed && enemy.footing.land_timer <= 0.f && is_path_ended && to.length() > ( enemy.pursuit.reach_timer > 0.f ? PursuitComponent::stand_off : 0.5f ) && to.length() < 2.6f && height < 1.2f;
	if ( ! is_wanted )
	{
		if ( enemy.patrol.is_led ) { enemy.patrol.is_led = false; enemy.patrol.path.clear(); }
		return;
	}
	enemy.patrol.is_led = true;

	// 壁には入らず、床の無い所へは出ない（x と z を別々に進めて、横へすべる）
	Vector position = pos;
	const Vector step = to * ( ( std::min )( 1.f, 2.8f * dt / to.length() ) );
	for ( const Vector& move : { Vector( step.x(), 0.f, 0.f ), Vector( 0.f, 0.f, step.z() ) } )
	{
		const float length = move.length();
		if ( length < 1e-4f ) { continue; }
		const Vector next = position + move, body = Vector( 0.f, 0.8f, 0.f );
		if ( physics_manager_->ray_test( position + body, next + move * ( 0.3f / length ) + body ) || ! chase::find_floor( * physics_manager_, player, next + Vector( 0.f, 0.6f, 0.f ), 1.05f ) ) { continue; }
		position = next;
	}
	core::math::Quaternion facing;
	facing.set_yaw_pitch_roll( std::atan2( to.x(), to.z() ), 0.f, 0.f );
	enemy.transform.transform.set_rotation( facing );
	enemy.transform.transform.set_position( position );
}

} // namespace blue_sky::ecs
