#include "GunSystem.h"

#include <blue_sky/chase/ChaseBurst.h>
#include <blue_sky/DebugLog.h>
#include <blue_sky/ai/EnemyPerception.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/component/SmokeComponent.h>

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

void GunSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& enemies = game.enemies;

	for ( auto& enemy : enemies ) { update_enemy( game, enemy ); }
}

void GunSystem::update_enemy( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& player = game.player;
	auto& enemies = game.enemies;

	constexpr float aim_time = 1.8f;    // 狙いはじめてから撃つまでの時間 (s)。変えたら、音（chase-gun-aim.ogg）も作り直して合わせる
	const float dt = time_manager_->get_delta_time();

	enemy.gun.is_aiming = false;
	if ( enemy.gun.shot_hold_timer > 0.f ) { enemy.gun.shot_hold_timer -= dt; }

	// 後から気づいた方は、先に構えた方が撃つころまで待つ（どちらが撃ってくるかが分かるように）
	const bool is_other_aiming = enemy.gun.aim_timer <= 0.f && std::any_of( enemies.begin(), enemies.end(), [&] ( const chase::Enemy& other ) { return & other != & enemy && ( ( other.gun.aim_timer > 0.f && other.gun.aim_timer < 1.5f ) || other.gun.burst_left > 0 ); } );

	const auto shot_target = find_shot_target( game, enemy );
	if ( enemy.gun.react_timer > 0.f ) { enemy.gun.react_timer -= dt; }
	if ( enemy.gun.no_aim_timer > 0.f ) { enemy.gun.no_aim_timer -= dt; }

	// 気づいてすぐには構えない（「見つけた！」と言う間。この間に、陰へ走れる）
	const bool is_ready = enemy.gun.react_timer <= 0.f && enemy.gun.no_aim_timer <= 0.f && enemy.footing.land_timer <= 0.f && ! enemy.patrol.is_airborne() && enemy.pursuit.prev_state == static_cast< int >( ai::AlertState::Alarmed );

	// 撃つのを優先する : 弾が届く間は足を止めて撃ち、届かなくなったら追いかける。もう 1 体が構えている間は、待たずに近づく
	const bool can_keep_aim = enemy.gun.aim_timer > 0.f && enemy.gun.lost_aim_time < 0.5f && player.hiding.phase == HidingComponent::Phase::None && enemy.alert.state == ai::AlertState::Alarmed && ! enemy.perception.downed;
	enemy.gun.is_shooting = enemy.gun.burst_left > 0 || ( enemy.gun.no_aim_timer <= 0.f && ! is_other_aiming && ( shot_target || ( can_keep_aim && enemy.gun.shot_hold_timer <= 0.f ) ) );

	if ( enemy.gun.burst_left > 0 ) { update_burst( game, enemy ); }
	else if ( enemy.gun.shot_hold_timer <= 0.f && is_ready && ! is_other_aiming && ( shot_target || can_keep_aim ) )
	{
		const Vector eye = enemy.transform.transform.get_position() + Vector( 0.f, enemy.perception.eye_height, 0.f );
		if ( shot_target ) { enemy.gun.aim_point = * shot_target + Vector( 0.f, 0.1f, 0.f ); }    // 見えなくなったら、最後に見た所を狙ったまま待つ

		// 体ごとこちらを向く
		const Vector to_aim = enemy.gun.aim_point - eye;
		core::math::Quaternion facing;
		facing.set_yaw_pitch_roll( std::atan2( to_aim.x(), to_aim.z() ), 0.f, 0.f );
		enemy.transform.transform.set_rotation( facing );

		if ( enemy.gun.aim_timer <= 0.f ) { sound_request::play_at( enemy.entity, enemy.voice.get_sound_name( "aim" ).c_str(), eye ); }
		enemy.gun.aim_timer += dt;
		enemy.gun.lost_aim_time = shot_target ? 0.f : enemy.gun.lost_aim_time + dt;
		enemy.gun.is_aiming = true;

		// 陰に入られても、銃が上がりきっていれば、最後に見た所へ数発撃つ（撃たれていると、はっきり分かるように）
		const bool is_suppressing = ! shot_target && enemy.gun.aim_timer >= chase_burst::arm_time;

		// 銃口の先に壁・屋根があって撃てないままなら、構えるのをやめて、撃てる所まで動く
		if ( enemy.gun.aim_timer >= aim_time + 0.4f ) { enemy.gun.no_aim_timer = 1.5f; }
		if ( ( enemy.gun.aim_timer >= aim_time || is_suppressing ) && chase::is_open_to_player( * physics_manager_, player, enemy.gun.muzzle, enemy.gun.aim_point ) )
		{
			enemy.gun.burst_left  = chase_burst::rounds;
			enemy.gun.burst_hits  = enemy.gun.burst_blind = 0;
			enemy.gun.burst_timer = 0.f;
			if ( ! is_suppressing ) { enemy.gun.aim_point = chase_burst::get_first_aim( enemy.gun.muzzle, enemy.gun.aim_point ); }
		}
	}
	else
	{
		if ( enemy.gun.aim_timer > 0.f )
		{
			sound_request::stop( enemy.entity, enemy.voice.get_sound_name( "aim" ).c_str() );    // 狙いを外せた。腕の力が抜ける音で、隠れられたと分かる
			sound_request::play_at( enemy.entity, enemy.voice.get_sound_name( "unaim" ).c_str(), enemy.gun.muzzle );
		}
		enemy.gun.aim_timer = enemy.gun.lost_aim_time = 0.f;
	}
}

void GunSystem::update_burst( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& run = game.run;
	auto& player = game.player;

	const float dt = time_manager_->get_delta_time();

	if ( enemy.perception.downed ) { enemy.gun.burst_left = 0; enemy.gun.aim_timer = 0.f; return; }

	enemy.gun.is_aiming = true;
	const auto target = find_shot_target( game, enemy );
	if ( target ) { enemy.gun.aim_point = chase_burst::track( enemy.gun.aim_point, * target + Vector( 0.f, 0.1f, 0.f ), dt ); }    // 見えなくなったら、最後に狙った所へ撃ち続ける

	const Vector to_aim = enemy.gun.aim_point - enemy.transform.transform.get_position();
	core::math::Quaternion facing;
	facing.set_yaw_pitch_roll( std::atan2( to_aim.x(), to_aim.z() ), 0.f, 0.f );
	enemy.transform.transform.set_rotation( facing );

	auto random = [&] ( float from, float to ) { return std::uniform_real_distribution< float >( from, to )( run.random ); };

	for ( enemy.gun.burst_timer -= dt; enemy.gun.burst_timer <= 0.f && enemy.gun.burst_left > 0; enemy.gun.burst_timer += chase_burst::interval )
	{
		--enemy.gun.burst_left;
		if ( ! target && ++enemy.gun.burst_blind >= chase_burst::blind_rounds ) { enemy.gun.burst_left = 0; }

		// 最後の 1 発だけ、路地に返るこだまが長く残る
		sound_request::play_at( enemy.entity, enemy.voice.get_sound_name( enemy.gun.burst_left == 0 ? "shot" : enemy.gun.burst_left % 3 == 0 ? "rapid1" : enemy.gun.burst_left % 3 == 1 ? "rapid2" : "rapid3" ).c_str(), enemy.gun.muzzle );
		enemy.gun.recoil = 0.45f;
		enemy.gun.bullet_timer = 0.06f;
		enemy.gun.bullet_from = enemy.gun.muzzle;

		const float distance = ( enemy.gun.aim_point - enemy.gun.muzzle ).length();
		const bool is_hit = target && ( enemy.gun.aim_point - ( * target + Vector( 0.f, 0.1f, 0.f ) ) ).length() < chase_burst::hit_radius && random( 0.f, 1.f ) < chase_burst::get_hit_rate( distance );
		if ( is_hit )
		{
			++enemy.gun.burst_hits;
			run.attacker = enemy.index;
			enemy.gun.bullet_to = enemy.gun.aim_point;
			enemy.gun.is_wall_hit = false;
			player.health.hp  = ( std::max )( 0.f, player.health.hp - chase_burst::damage );
			player.health.hit_flash  = 0.35f;
			player.health.hurt_timer = HealthComponent::hurt_time;
			sound_request::play( player.entity, "shot-hit" );
		}
		else
		{
			// 少しずつ散って、体の横を抜け、後ろの壁や地面に当たる
			const float spread = 0.03f * distance;
			const Vector side = Vector( to_aim.z(), 0.f, - to_aim.x() ) * ( 1.f / ( std::max )( 0.001f, std::hypot( to_aim.x(), to_aim.z() ) ) );
			const Vector passed = ( enemy.gun.aim_point + side * ( random( -1.f, 1.f ) * spread ) + Vector( 0.f, random( -0.5f, 1.f ) * spread, 0.f ) - enemy.gun.bullet_from ) * 1.8f;
			const auto wall = physics_manager_->ray_test_closest( enemy.gun.bullet_from, enemy.gun.bullet_from + passed, & player.body.handle );
			enemy.gun.bullet_to = enemy.gun.bullet_from + passed * ( wall.hit ? wall.fraction : 1.f );    // 弾の筋は、当たった壁で止める
			enemy.gun.is_wall_hit = wall.hit;
			player.health.miss_flash = 0.25f;
			if ( enemy.gun.burst_left % 3 == 0 ) { sound_request::play( player.entity, "shot-miss" ); }
		}
		if ( player.health.hp <= 0.f ) { enemy.gun.burst_left = 0; }
	}

	if ( enemy.gun.burst_left == 0 )
	{
		enemy.gun.aim_timer = enemy.gun.lost_aim_time = 0.f;
		enemy.gun.shot_hold_timer = enemy.gun.burst_hits > 0 ? 1.4f : 0.6f;    // 撃ち終えた後の間。足が鈍っていても、近くの角の裏まで届く
		debug_log( string_t( enemy.is_lookout() ? "[追いかけっこ] 見張りの連射　当たり " : "[追いかけっこ] 連射　当たり " ) + std::to_string( enemy.gun.burst_hits ) + " 発・体力 " + std::to_string( static_cast< int >( player.health.hp ) ) + "・距離 " + std::to_string( static_cast< int >( ( enemy.gun.aim_point - enemy.gun.muzzle ).length() ) ) + "m" );
	}
}

std::optional< core::math::Vector > GunSystem::find_shot_target( chase::Game& game, const chase::Enemy& enemy ) const
{
	auto& player = game.player;

	if ( ! enemy.gun.is_armed || enemy.perception.downed || enemy.alert.state != ai::AlertState::Alarmed ) { return std::nullopt; }
	if ( player.perceivable.is_hidden ) { return std::nullopt; }

	// 深手を負った相手には、もう撃たない。歩いて行ける所なら、捕まえに行く
	if ( player.health.get_wound() == HealthComponent::Wound::Deep && enemy.pursuit.is_reachable && ! enemy.is_lookout() ) { return std::nullopt; }

	const Vector ppos  = player.get_position();
	const Vector eye   = enemy.transform.transform.get_position() + Vector( 0.f, enemy.perception.eye_height, 0.f );
	const Vector chest = player.get_chest();
	const Vector to    = chest - eye;
	const float  distance = to.length();

	// すぐそばでは撃たず、捕まえに行く
	// （木箱の上などにいて手が届かないなら、すぐそばからでも撃つ）
	const bool is_in_reach = std::abs( ppos.y() - enemy.transform.transform.get_position().y() ) < 1.4f;
	if ( ( distance < 2.5f && is_in_reach ) || distance > enemy.perception.cone.view_distance ) { return std::nullopt; }

	// 足音が聞こえただけでは撃てない。地上から屋根の上を狙うときは、見つけた敵がそちらを向いている（EnemySenseSystem）
	const bool is_same_height = std::abs( ppos.y() - enemy.transform.transform.get_position().y() ) < 2.f;
	if ( ppos.y() > 2.f && ! is_same_height ? ! enemy.perception.target_visible : ! ai::is_in_view_cone( eye, enemy.transform.transform.forward(), enemy.perception.cone, chest ) ) { return std::nullopt; }

	// 銃から見て、さえぎる物が無い所を狙う。まず胸、隠れていれば頭（低い物の陰で立っている）。頭は体の真上で調べ、覗いて横へ出した顔は狙わない。屋根の上の頭も狙わない
	std::vector< std::pair< Vector, float > > smokes;    // 視線を遮る煙の球（中心と半径）
	game.entity_manager.for_each< SmokeComponent, core::ecs::TransformComponent >( [&] ( core::ecs::EntityId, const auto& s, const auto& t ) { smokes.emplace_back( t.transform.get_position(), s.radius ); } );
	const Vector forward = enemy.transform.transform.forward();
	const Vector gun = enemy.transform.transform.get_position() + Vector( forward.z(), 0.f, -forward.x() ) * 0.43f + Vector( 0.f, 1.14f, 0.f );    // 右の肩（銃を構える所）
	auto is_open = [&] ( const Vector& point )
	{
		// 目から見えて、銃からも届くこと。体を寄せた壁・薄い板も、さえぎる物として数える
		// 弾は銃口から point の少し上へ飛ぶ。入口の上の壁・屋根の縁をかすめて抜けないよう、その筋も調べる
		if ( ! chase::is_open_to_player( * physics_manager_, player, eye, point ) || ! chase::is_open_to_player( * physics_manager_, player, gun, point ) || ! chase::is_open_to_player( * physics_manager_, player, gun, point + Vector( 0.f, 0.1f, 0.f ) ) ) { return false; }

		return std::none_of( smokes.begin(), smokes.end(), [&] ( const auto& s ) { return ai::segment_intersects_sphere( eye, point, s.first, s.second ); } );
	};

	if ( is_open( chest ) ) { return chest; }

	const Vector head = ppos + Vector( 0.f, player.posture.get_eye_height(), 0.f );
	if ( ppos.y() < 2.f && is_open( head ) ) { return head; }

	return std::nullopt;
}

} // namespace blue_sky::ecs
