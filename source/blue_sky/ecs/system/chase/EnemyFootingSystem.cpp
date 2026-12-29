#include "EnemyFootingSystem.h"

#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/chase/Floor.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>

namespace blue_sky::ecs
{

using core::math::Vector;

void EnemyFootingSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& enemies = game.enemies;

	for ( auto& enemy : enemies ) { update_enemy( game, enemy ); }
}

void EnemyFootingSystem::update_enemy( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& player = game.player;

	const float dt  = time_manager_->get_delta_time();
	Vector pos = enemy.transform.transform.get_position();
	if ( enemy.footing.land_timer > 0.f ) { enemy.footing.land_timer -= dt; }

	// 歩く面は粗く、床より 20cm ほど高い所もあるので、本当の床（階段の段・板の上も）へ足を付ける。足の下に床が無ければ落ちる
	if ( enemy.patrol.jump_timer < 0.f )
	{
		constexpr float reach = 0.6f;
		enemy.footing.fall_speed = enemy.patrol.is_falling ? enemy.footing.fall_speed + 14.f * dt : 0.f;
		const float drop = enemy.footing.fall_speed * dt;
		const float depth = reach + ( enemy.patrol.is_falling ? drop : 0.75f );    // 屋根のふちの段（約 60cm）は、落ちずに一段下りる
		auto floor = chase::find_floor( * physics_manager_, player, pos + Vector( 0.f, reach, 0.f ), depth );

		// 真下が細いすき間（階段と屋根の間 など）でも、足の幅のどこかが乗っていれば落ちない
		for ( const Vector& foot : { Vector( 0.18f, 0.f, 0.f ), Vector( -0.18f, 0.f, 0.f ), Vector( 0.f, 0.f, 0.18f ), Vector( 0.f, 0.f, -0.18f ) } )
		{
			if ( floor ) { break; }
			floor = chase::find_floor( * physics_manager_, player, pos + foot + Vector( 0.f, reach, 0.f ), depth );
		}
		if ( floor )
		{
			pos.set_y( * floor );
			if ( enemy.patrol.is_falling )
			{
				enemy.patrol.path.clear();
				if ( enemy.footing.fall_speed < 4.7f ) { enemy.footing.was_airborne = false; }    // 80cm より低い段なら、着地で固まらない（ふちで落ちては戻るのを繰り返し、動けなくなっていた）
			}
			enemy.patrol.is_falling = false;
		}
		else if ( pos.y() > 0.01f )
		{
			pos.set_y( ( std::max )( 0.f, pos.y() - drop ) );
			enemy.patrol.is_falling = true;
		}
		enemy.transform.transform.set_position( pos );
	}

	// 着地 : 重い音がして、少しの間動けない
	if ( enemy.footing.was_airborne && ! enemy.patrol.is_airborne() )
	{
		enemy.footing.land_timer = 0.45f;
		const string_t sound = string_t( "step-" ) + floor_kind::get_name( floor_kind::get_floor( game.stage, pos ) );
		for ( const char_t* foot : { "-1", "-2" } ) { sound_request::play_at( enemy.entity, enemy.voice.get_sound_name( ( sound + foot ).c_str() ).c_str(), pos ); }
	}
	enemy.footing.was_airborne = enemy.patrol.is_airborne();

	enemy.footing.position = enemy.transform.transform.get_position();
}

} // namespace blue_sky::ecs
