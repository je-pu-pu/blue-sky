#include "Replay.h"

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs::replay
{

using core::math::Vector;
using Moment = ChaseRunComponent::Moment;

namespace
{

float smooth( float x )
{
	const float t = std::clamp( x, 0.f, 1.f );
	return t * t * ( 3.f - 2.f * t );
}

float mix_angle( float a, float b, float t )
{
	return a + std::remainder( b - a, 6.2831853f ) * t;
}

} // namespace

Moment get_moment( const chase::Game& game )
{
	Moment m;
	m.time = game.run.clock;
	m.eye = game.player.get_eye();
	m.yaw = game.player.fps.yaw;
	m.pitch = game.player.fps.pitch;
	for ( const auto& enemy : game.enemies )
	{
		const Vector forward = enemy.transform.transform.forward();
		m.enemies.push_back( { enemy.transform.transform.get_position(), std::atan2( forward.x(), forward.z() ), enemy.alert.state, enemy.perception.downed } );
	}
	return m;
}

std::vector< Moment > join( const ChaseRunComponent& run )
{
	std::vector< Moment > joined = run.notice.after;
	for ( const auto& m : run.recent )
	{
		if ( joined.empty() || m.time > joined.back().time ) { joined.push_back( m ); }
	}
	return joined;
}

float get_reveal_time( const ChaseRunComponent& run )
{
	return rewind_time + turn_time + ( run.notice.is_heard ? ring_time : 0.f );
}

float get_total_time( const ChaseRunComponent& run )
{
	return get_reveal_time( run ) + light_time + hold_time;
}

float get_time( const ChaseRunComponent& run )
{
	return get_total_time( run ) - run.end_timer;
}

Moment get_moment_at( const ChaseRunComponent& run, float time )
{
	if ( run.rewind.empty() ) { return {}; }

	const float position = ( 1.f - smooth( time / rewind_time ) ) * static_cast< float >( run.rewind.size() - 1 );
	const std::size_t i = static_cast< std::size_t >( position );
	if ( i + 1 >= run.rewind.size() ) { return run.rewind.back(); }

	const auto& a = run.rewind[ i ];
	const auto& b = run.rewind[ i + 1 ];
	const float t = position - static_cast< float >( i );
	if ( b.time - a.time > sample_interval * 4.f ) { return t < 0.5f ? a : b; }    // 記録の間が空いている所は、つながずに飛ばす

	Moment m = a;
	m.eye = a.eye + ( b.eye - a.eye ) * t;
	m.yaw = mix_angle( a.yaw, b.yaw, t );
	m.pitch = a.pitch + ( b.pitch - a.pitch ) * t;
	for ( std::size_t n = 0; n < m.enemies.size() && n < b.enemies.size(); ++n )
	{
		m.enemies[ n ].position = a.enemies[ n ].position + ( b.enemies[ n ].position - a.enemies[ n ].position ) * t;
		m.enemies[ n ].yaw = mix_angle( a.enemies[ n ].yaw, b.enemies[ n ].yaw, t );
	}
	return m;
}

Vector get_robot_eye( const Moment::EnemyPose& pose )
{
	return pose.position + Vector( std::sin( pose.yaw ) * 0.2f, 1.49f, std::cos( pose.yaw ) * 0.2f );
}

float get_ring_radius( const ChaseRunComponent& run, float time )
{
	const float age = time - rewind_time - turn_time;
	if ( age <= 0.f || run.rewind.empty() ) { return 0.f; }
	if ( ! run.notice.is_heard || ! run.notice.enemy ) { return age * 5.f; }

	const Vector to = run.rewind.front().enemies[ * run.notice.enemy ].position - run.notice.place;
	return ( std::max )( 1.f, std::hypot( to.x(), to.z() ) ) * age / ring_time;
}

View get_view( const ChaseRunComponent& run, float time, float default_fov )
{
	const auto m = get_moment_at( run, time );
	View view{ m.eye, m.yaw, m.pitch, default_fov };
	if ( time <= rewind_time || run.rewind.empty() ) { return view; }

	auto look_at = [&] ( const Vector& target, float& yaw, float& pitch )
	{
		const Vector to = target - view.eye;
		if ( std::hypot( to.x(), to.z() ) > 0.05f ) { yaw = std::atan2( to.x(), to.z() ); }
		pitch = - std::atan2( to.y(), std::hypot( to.x(), to.z() ) );
	};

	const float turn = smooth( ( time - rewind_time ) / turn_time );
	float yaw = m.yaw, pitch = m.pitch;

	if ( ! run.notice.enemy )
	{
		// 仕掛け : 触れた足元を見下ろす
		look_at( run.notice.place + Vector( std::sin( m.yaw ), 0.f, std::cos( m.yaw ) ) * 1.3f, yaw, pitch );
	}
	else
	{
		const Vector robot = get_robot_eye( m.enemies[ * run.notice.enemy ] );
		look_at( robot, yaw, pitch );

		if ( run.notice.is_heard )
		{
			// 音 : 足元から、ロボットの方へ広がる輪を目で追う
			const float chased = smooth( get_ring_radius( run, time ) / ( std::max )( 1.f, std::hypot( robot.x() - run.notice.place.x(), robot.z() - run.notice.place.z() ) ) );
			pitch = 0.75f + ( pitch - 0.75f ) * chased;
		}

		// 遠いロボットには、少し寄る
		const float near_fov = std::clamp( std::atan( 2.6f / ( std::max )( 0.5f, ( robot - view.eye ).length() ) ) * 2.f * 57.2958f, 26.f, default_fov );
		const float zoom = run.notice.is_heard ? smooth( ( time - rewind_time - turn_time - ring_time * 0.5f ) / ( ring_time * 0.5f ) ) : turn;
		view.fov = default_fov + ( near_fov - default_fov ) * zoom;
	}

	view.yaw = mix_angle( m.yaw, yaw, turn );
	view.pitch = m.pitch + ( pitch - m.pitch ) * turn;
	return view;
}

} // namespace blue_sky::ecs::replay
