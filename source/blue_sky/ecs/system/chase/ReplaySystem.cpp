#include "ReplaySystem.h"

#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/chase/Replay.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void ReplaySystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;

	if ( game.run.is_replaying ) { play( game ); }
	else if ( game.is_playing() ) { record( game ); }
}

void ReplaySystem::record( chase::Game& game ) const
{
	auto& run = game.run;
	run.clock += time_manager_->get_delta_time();
	if ( ! run.recent.empty() && run.clock - run.recent.back().time < replay::sample_interval ) { return; }

	run.recent.push_back( replay::get_moment( game ) );
	while ( run.recent.front().time < run.clock - replay::keep_time ) { run.recent.pop_front(); }

	auto follow = [&] ( ChaseRunComponent::Notice& notice )
	{
		if ( ! notice.after.empty() && run.clock - notice.after.front().time < replay::keep_time ) { notice.after.push_back( run.recent.back() ); }
	};
	for ( auto& notice : run.notices ) { follow( notice ); }
	follow( run.trap_notice );
}

void ReplaySystem::play( chase::Game& game ) const
{
	auto& run = game.run;
	const auto& notice = run.notice;
	const float time = replay::get_time( run ), previous = time - time_manager_->get_delta_time();
	const float reveal = replay::get_reveal_time( run );
	auto passes = [&] ( float t ) { return previous < t && time >= t; };

	// 敵を、記録の位置へ置く
	const auto moment = replay::get_moment_at( run, time );
	for ( auto& enemy : game.enemies )
	{
		if ( enemy.index >= moment.enemies.size() ) { continue; }
		auto pose = moment.enemies[ enemy.index ];

		// 音で気づいたロボットは、輪が届くまでは気づいていない。届いたら、こちらを向く
		if ( notice.is_heard && notice.enemy == enemy.index && time > replay::rewind_time )
		{
			const Vector to = notice.place - pose.position;
			const float x = std::clamp( ( time - reveal ) / 0.3f, 0.f, 1.f );
			pose.state = time < reveal ? ai::AlertState::Unaware : ai::AlertState::Alarmed;
			pose.yaw += std::remainder( std::atan2( to.x(), to.z() ) - pose.yaw, 6.2831853f ) * x * x * ( 3.f - 2.f * x );
		}

		core::math::Quaternion q;
		q.set_yaw_pitch_roll( pose.yaw, 0.f, 0.f );
		enemy.transform.transform.set_position( pose.position );
		enemy.transform.transform.set_rotation( q );
		enemy.alert.state = pose.state;
		enemy.perception.downed = pose.is_down;
		enemy.perception.target_visible = false;
		enemy.perception.last_seen_position = notice.place;    // 赤い灯の首は、ここを向く
	}

	// 音
	auto* player = game.player.entity;
	if ( passes( replay::rewind_time + replay::turn_time ) && ! notice.sound.empty() ) { sound_request::play_at( player, notice.sound.c_str(), notice.place ); }
	if ( passes( reveal ) && notice.enemy )
	{
		const auto& enemy = game.enemies[ * notice.enemy ];
		sound_request::play_at( enemy.entity, enemy.voice.get_sound_name( "found" ).c_str(), enemy.transform.transform.get_position() + Vector( 0.f, 1.4f, 0.f ) );
	}
}

} // namespace blue_sky::ecs
