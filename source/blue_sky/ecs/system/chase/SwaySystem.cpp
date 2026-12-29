#include "SwaySystem.h"

#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

namespace
{

constexpr float body_radius = 0.32f;

/// ばねで目標へ近づける。damping が小さいほど、行き過ぎて揺れる
void spring( float& value, float& velocity, float goal, float stiffness, float damping, float dt )
{
	velocity += ( ( goal - value ) * stiffness - velocity * damping ) * dt;
	value += velocity * dt;
}

/// 体が、高さ bottom .. top にかかっているか
bool is_at_height( const chase::Player& player, float bottom, float top )
{
	const float feet = player.get_position().y();
	return feet < top && player.get_eye().y() + 0.2f > bottom;
}

/// 触れはじめたときだけ、音を鳴らす
void touch( chase::Game& game, SwayComponent& sway, bool is_touched, const char_t* sound, float volume )
{
	if ( is_touched && ! sway.is_touched && game.player.hiding.phase == HidingComponent::Phase::None ) { sound_request::play_at_volume( game.player.entity, sound, volume ); }
	sway.is_touched = is_touched;
}

} // namespace

void SwaySystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || found->run.is_replaying ) { return; }    // 見せ直す間は、時間が止まっている
	auto& game = * found;

	const float dt = ( std::min )( time_manager_->get_delta_time(), 1.f / 30.f );
	for ( auto& [ id, tuple ] : get_component_list() )
	{
		auto& sway = * std::get< SwayComponent* >( tuple );
		sway.clock += dt;
		switch ( sway.kind )
		{
		case SwayComponent::Kind::Hang:   update_hang( game, sway, dt );   break;
		case SwayComponent::Kind::Canopy: update_canopy( game, sway, dt ); break;
		case SwayComponent::Kind::Stack:  update_stack( game, sway, dt );  break;
		}
	}
}

void SwaySystem::update_hang( chase::Game& game, SwayComponent& sway, float dt ) const
{
	const auto& player = game.player;
	const Vector normal( std::sin( sway.yaw ), 0.f, std::cos( sway.yaw ) ), along( std::cos( sway.yaw ), 0.f, - std::sin( sway.yaw ) );
	const Vector to = player.get_position() - sway.origin;
	const float across = to.x() * normal.x() + to.z() * normal.z(), beside = to.x() * along.x() + to.z() * along.z();

	// 触れている間は、来た方の反対へ押される。通り抜けて離れると、揺れて戻る
	const bool is_touched = std::abs( across ) < body_radius + 0.25f && std::abs( beside ) < sway.size.x() * 0.5f + body_radius && is_at_height( player, sway.origin.y() - sway.size.y(), sway.origin.y() );
	if ( is_touched && ! sway.is_touched ) { sway.side = across > 0.f ? -1.f : 1.f; }
	touch( game, sway, is_touched, "cloth", 0.6f );

	const float count = static_cast< float >( sway.parts.size() ), length = sway.size.y() / count;
	Vector top = sway.origin;
	for ( std::size_t i = 0; i < sway.parts.size(); ++i )
	{
		auto& part = sway.parts[ i ];
		const float depth = static_cast< float >( i + 1 ) / count;
		const float wind = ( 0.05f + 0.10f * depth ) * std::sin( sway.clock * 1.7f - depth * 1.4f ) + 0.05f * depth * std::sin( sway.clock * 4.3f - depth * 2.6f );
		const float goal = is_touched ? sway.side * ( 0.75f + 0.55f * depth ) : wind;

		float angle = part.offset.x(), speed = part.velocity.x();
		spring( angle, speed, goal, 85.f - 40.f * depth, 3.4f, dt );    // 下ほど遅れて、しなる
		angle = std::clamp( angle, -1.5f, 1.5f );
		part.offset.set_x( angle );
		part.velocity.set_x( speed );

		const Vector bottom = top + ( normal * std::sin( angle ) - Vector( 0.f, std::cos( angle ), 0.f ) ) * length;
		if ( auto* t = chase::find_transform( game, part.entity_id ) )
		{
			core::math::Quaternion q;
			q.set_yaw_pitch_roll( sway.yaw, -angle, 0.f );
			t->transform.set_rotation( q );
			t->transform.set_position( bottom );
		}
		top = bottom;
	}
}

void SwaySystem::update_canopy( chase::Game& game, SwayComponent& sway, float dt ) const
{
	const auto& player = game.player;
	const Vector to = player.get_position() - sway.origin;
	const bool is_touched = std::abs( to.x() ) < sway.size.x() * 0.5f && std::abs( to.z() ) < sway.size.z() * 0.5f && is_at_height( player, sway.origin.y() - 0.1f, sway.origin.y() + 0.1f );
	touch( game, sway, is_touched, "cloth", 0.9f );

	for ( auto& part : sway.parts )
	{
		float y = part.offset.y(), speed = part.velocity.y();
		spring( y, speed, is_touched ? -0.45f : 0.012f * std::sin( sway.clock * 1.9f ), 90.f, 4.f, dt );
		part.offset.set_y( std::clamp( y, -0.6f, 0.3f ) );
		part.velocity.set_y( speed );
		if ( auto* t = chase::find_transform( game, part.entity_id ) ) { t->transform.set_position( part.home + part.offset ); }
	}
}

void SwaySystem::update_stack( chase::Game& game, SwayComponent& sway, float dt ) const
{
	const auto& player = game.player;
	const Vector ppos = player.get_position();
	const bool is_touched = std::abs( ppos.x() - sway.origin.x() ) < sway.size.x() * 0.5f + body_radius && std::abs( ppos.z() - sway.origin.z() ) < sway.size.z() * 0.5f + body_radius && is_at_height( player, sway.origin.y(), sway.origin.y() + sway.size.y() );
	touch( game, sway, is_touched, "hide-boxes", 0.45f );

	for ( auto& part : sway.parts )
	{
		// 体に近い箱ほど、大きく押しのけられる
		Vector goal( 0.f, 0.f, 0.f );
		Vector away = part.home - ppos;
		away.set_y( 0.f );
		const float distance = away.length(), reach = 0.95f;
		if ( is_touched && distance < reach ) { goal = ( distance > 0.05f ? away * ( 1.f / distance ) : Vector( 1.f, 0.f, 0.f ) ) * ( 0.5f * ( 1.f - distance / reach ) + 0.05f ); }

		float x = part.offset.x(), z = part.offset.z(), vx = part.velocity.x(), vz = part.velocity.z();
		spring( x, vx, goal.x(), 140.f, 11.f, dt );
		spring( z, vz, goal.z(), 140.f, 11.f, dt );
		part.offset = Vector( x, 0.f, z );
		part.velocity = Vector( vx, 0.f, vz );

		if ( auto* t = chase::find_transform( game, part.entity_id ) )
		{
			core::math::Quaternion q;
			q.set_yaw_pitch_roll( ( x - z ) * 0.7f, 0.f, 0.f );
			t->transform.set_rotation( q );
			t->transform.set_position( part.home + part.offset );
		}
	}
}

} // namespace blue_sky::ecs
