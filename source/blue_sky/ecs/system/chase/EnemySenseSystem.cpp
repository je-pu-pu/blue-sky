#include "EnemySenseSystem.h"

#include <blue_sky/DebugLog.h>
#include <blue_sky/ai/EnemyPerception.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void EnemySenseSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& enemies = game.enemies;

	for ( auto& enemy : enemies ) { update_enemy( game, enemy ); }
}

void EnemySenseSystem::update_enemy( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& player = game.player;

	const float dt = time_manager_->get_delta_time();

	// 倒されても、しばらくすると起きる（先に倒しておけば終わり、にならないように）
	if ( enemy.perception.downed )
	{
		enemy.pursuit.down_timer += dt;
		if ( enemy.pursuit.down_timer >= 12.f )
		{
			enemy.perception.downed = false;
			player.tool.carried.reset();
			enemy.perception.last_seen_position = enemy.pursuit.known_position = enemy.transform.transform.get_position();
			enemy.perception.has_last_seen = true;
			enemy.alert.awareness = 0.5f;
			chase::say( game, enemy, "reboot" );
			enemy.pursuit.prev_state = static_cast< int >( ai::AlertState::Suspicious );    // 起きてすぐ「なんだ？」を重ねない
		}
	}
	else
	{
		enemy.pursuit.down_timer = 0.f;
		enemy.pursuit.is_body_found = false;
	}

	enemy.pursuit.since_detected += dt;
	enemy.pursuit.is_roof_seen = false;
	if ( enemy.perception.downed ) { return; }

	see_ground( game, enemy );
	see_roof( game, enemy );
}

void EnemySenseSystem::see_ground( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& player = game.player;

	const Vector pos = enemy.transform.transform.get_position();
	const Vector eye = pos + Vector( 0.f, enemy.perception.eye_height, 0.f );
	const Vector ppos = player.get_position();

	// 地上 : 見る・聞くは PerceptionSystem がしている。どちらで気づいたかを、画面に出すために調べる
	if ( enemy.perception.target_visible && enemy.perception.target_id == game.stage.player_id )
	{
		enemy.pursuit.since_detected = 0.f;
		enemy.pursuit.known_position = ppos;
		if ( const auto floor = chase::find_floor( * physics_manager_, player, ppos + Vector( 0.f, 0.3f, 0.f ), 8.f ) ) { enemy.pursuit.known_position.set_y( * floor ); }    // 飛び降りる途中なら、着地する所
		auto is_seen = [&] ( const Vector& point ) { return ai::is_in_view_cone( eye, enemy.transform.transform.forward(), enemy.perception.cone, point ) && chase::is_open_to_player( * physics_manager_, player, eye, point + Vector( 0.f, 0.1f, 0.f ) ); };
		const bool is_body_seen = is_seen( ppos ) || is_seen( ppos + player.perceivable.body_offset );
		enemy.pursuit.cause = is_body_seen ? ( enemy.sentry ? "屋根の見張りに見られた" : "姿を見られた" ) : player.posture.noise_cause;
		enemy.pursuit.cause_sound = is_body_seen ? "" : player.posture.noise_sound;
	}
	else if ( enemy.perception.target_visible )
	{
		// 空き缶や植木鉢の音 : プレイヤーを見つけて追っている間は、気にしない
		auto* target = game.entity_manager.find( enemy.perception.target_id );
		auto* source = target ? target->get_component< PerceivableComponent >() : nullptr;
		if ( source && source->is_minor && enemy.alert.state == ai::AlertState::Alarmed && enemy.pursuit.since_detected < 1.5f )
		{
			enemy.perception.target_visible = false;
			enemy.perception.last_seen_position = enemy.pursuit.known_position;
			return;
		}

		// 花火の音など。プレイヤーを追うのをやめて、そちらを見に行く
		// プレイヤーを見つけたわけではないので、赤（見つけて追っている）にはしない
		enemy.pursuit.since_detected = 0.6f;
		enemy.pursuit.known_position = Vector( enemy.perception.last_seen_position.x(), 0.f, enemy.perception.last_seen_position.z() );
		if ( const auto floor = chase::find_floor( * physics_manager_, player, enemy.perception.last_seen_position + Vector( 0.f, 0.3f, 0.f ), 8.f ) ) { enemy.pursuit.known_position.set_y( * floor ); }
		enemy.alert.awareness = 0.69f;
		enemy.alert.state = ai::AlertState::Searching;
		enemy.pursuit.has_arrived = false;
		enemy.pursuit.search_time = enemy.pursuit.approach_time = enemy.pursuit.stuck_time = 0.f;
		enemy.pursuit.searched.clear();
		enemy.pursuit.peek = SIZE_MAX;
	}
	// 仲間が倒れているのに気づいたら、そこを調べに行く。プレイヤーを追っている間は、そちらが先
	else if ( enemy.alert.state != ai::AlertState::Alarmed && enemy.pursuit.since_detected > 3.f )
	{
		find_downed_enemy( game, enemy );
	}
}

void EnemySenseSystem::find_downed_enemy( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& enemies = game.enemies;

	const Vector pos = enemy.transform.transform.get_position();
	const Vector eye = pos + Vector( 0.f, enemy.perception.eye_height, 0.f );

	// target の手前まで、さえぎる物が無いか
	auto is_clear = [&] ( const Vector& target )
	{
		const Vector to = target - eye;
		return to.length() <= 0.6f || ! physics_manager_->ray_test( eye, target - to * ( 0.6f / to.length() ) );
	};

	for ( auto& other : enemies )
	{
		if ( & other == & enemy || other.pursuit.is_body_found || ! other.perception.downed ) { continue; }
		const Vector body = other.transform.transform.get_position();
		const Vector point = body + Vector( 0.f, 0.5f, 0.f );
		if ( ! ai::is_in_view_cone( eye, enemy.transform.transform.forward(), enemy.perception.cone, point ) || ! is_clear( point ) ) { continue; }

		other.pursuit.is_body_found = true;
		debug_log( "[追いかけっこ] 倒れている仲間に気づいた" + string_t( enemy.sentry ? "（見張り）" : "" ) );
		enemy.pursuit.since_detected = 0.6f;
		enemy.pursuit.known_position = enemy.perception.last_seen_position = body;
		enemy.perception.has_last_seen = true;
		enemy.pursuit.has_arrived = false;
		enemy.pursuit.search_time = enemy.pursuit.approach_time = enemy.pursuit.stuck_time = 0.f;
		enemy.pursuit.searched.clear();
		enemy.pursuit.peek = SIZE_MAX;
		enemy.alert.awareness = 0.69f;
		enemy.alert.state = ai::AlertState::Searching;
	}
}

void EnemySenseSystem::see_roof( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& player = game.player;

	const Vector pos = enemy.transform.transform.get_position();
	const Vector eye = pos + Vector( 0.f, enemy.perception.eye_height, 0.f );
	const Vector ppos = player.get_position();
	const float dt = time_manager_->get_delta_time();

	// 屋根 : ふだんは上を見ないが、警戒してからは屋根も探す。見えている間は、立ち止まって撃つ（屋根へ上がった敵は、地上と同じに前だけを見る）
	const bool is_searching = enemy.alert.state == ai::AlertState::Searching || enemy.alert.state == ai::AlertState::Alarmed;
	enemy.perception.cone.vertical_up_limit = is_searching ? 1.0472f : 0.3491f;    // 警戒している間は、すぐ上の木箱の上なども見上げる（ふだんは 20 度まで）
	if ( ppos.y() > 2.f )
	{
		const Vector chest = player.get_chest();
		const Vector to = chest - eye;
		enemy.pursuit.is_roof_seen = ! enemy.sentry && pos.y() < 2.f && is_searching && to.length() <= enemy.perception.cone.view_distance * player.perceivable.visibility && chase::is_open_to_player( * physics_manager_, player, eye, chest );
		const bool is_heard = std::hypot( to.x(), to.z() ) < player.posture.roof_noise_radius && std::abs( to.y() ) < 7.f;    // 上下に 2 階より離れると、聞こえない

		if ( enemy.pursuit.is_roof_seen || is_heard )
		{
			enemy.pursuit.since_detected = 0.f;
			enemy.pursuit.known_position = ppos;
			if ( const auto floor = chase::find_floor( * physics_manager_, player, ppos + Vector( 0.f, 0.3f, 0.f ), 8.f ) ) { enemy.pursuit.known_position.set_y( * floor ); }
			enemy.pursuit.cause = enemy.pursuit.is_roof_seen ? "屋根にいる姿を見られた" : "屋根の足音を聞かれた";
			enemy.pursuit.cause_sound = enemy.pursuit.is_roof_seen ? "" : player.posture.noise_sound;
			enemy.alert.awareness = ( std::min )( 1.f, enemy.alert.awareness + enemy.alert.gain_per_sec * dt );
			enemy.perception.last_seen_position = ppos;
			enemy.perception.has_last_seen = true;
		}

		if ( enemy.pursuit.is_roof_seen )
		{
			enemy.perception.target_visible = true;    // GunSystem が撃つ
			core::math::Quaternion q;
			q.set_yaw_pitch_roll( std::atan2( to.x(), to.z() ), 0.f, 0.f );
			enemy.transform.transform.set_rotation( q );
		}
	}
}

} // namespace blue_sky::ecs
