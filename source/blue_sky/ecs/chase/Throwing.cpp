#include "Throwing.h"

#include <blue_sky/ecs/component/chase/ClimbComponent.h>
#include <blue_sky/ecs/chase/RobotLook.h>

#include <core/ecs/Entity.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs::throwing
{

using core::math::Vector;

bool is_throwable( ChaseItem item )
{
	return item == ChaseItem::Firework || item == ChaseItem::Smoke || item == ChaseItem::Can || item == ChaseItem::Slingshot;
}

int get_count( const ToolComponent& tool, ChaseItem item )
{
	switch ( item )
	{
	case ChaseItem::Firework:  return tool.firework_count;
	case ChaseItem::Smoke:     return tool.smoke_count;
	case ChaseItem::Can:       return tool.held_can ? 1 : 0;
	case ChaseItem::Slingshot: return tool.stone_count;
	default:                   return 0;
	}
}

bool can_throw( const chase::Game& game )
{
	const auto& player = game.player;
	if ( const auto* climb = player.entity->get_component< ClimbComponent >(); climb && climb->is_climbing ) { return false; }
	return game.is_playing() && get_count( player.tool, player.tool.selected ) > 0 && player.hiding.phase == HidingComponent::Phase::None && ! player.tool.carried;
}

float get_speed( ChaseItem item, float charge )
{
	const float x = std::clamp( charge, 0.f, 1.f );
	if ( item == ChaseItem::Slingshot ) { return 16.f + 24.f * x; }
	return 2.f + 10.5f * std::pow( x, 1.2f );    // 足元に転がす .. 建物の向こう・屋根の上
}

void drop_after_hit( ThrownItemComponent& item )
{
	constexpr float back_rate = 0.12f, back_max = 2.5f;    // 戻る速さは、当たった速さのこの割合。ただし back_max (m/s) まで
	const float speed = item.velocity.length();
	const float back = ( std::min )( speed * back_rate, back_max );
	item.velocity = item.velocity * ( speed > 0.001f ? -back / speed : 0.f ) + Vector( 0.f, 1.2f, 0.f );
	item.gravity = 9.8f;
	item.bounces = ( std::max )( 1, item.bounces + 1 );
}

Launch get_launch( const core::physics::PhysicsManager& physics, const chase::Player& player, ChaseItem item, float charge )
{
	const bool is_sling = item == ChaseItem::Slingshot;

	// 手で投げる物は、見ている向きより少し上へ。強く投げるほど、山なりになる。パチンコは、見ている所へまっすぐ
	const float pitch = is_sling ? player.fps.pitch : ( std::max )( -1.3f, player.fps.pitch - 0.08f - 0.22f * charge );
	const float yaw = player.fps.yaw;
	const Vector direction( std::sin( yaw ) * std::cos( pitch ), - std::sin( pitch ), std::cos( yaw ) * std::cos( pitch ) );
	const Vector right( std::cos( yaw ), 0.f, - std::sin( yaw ) );

	// 壁に体を寄せていても、壁の向こうへは出さない
	const Vector eye = player.get_eye();
	const Vector hand = eye - Vector( 0.f, is_sling ? 0.07f : 0.14f, 0.f ) + right * ( is_sling ? 0.05f : 0.16f ) + direction * 0.45f;
	const Vector beyond = hand + ( hand - eye ) * 0.2f;
	const bool is_blocked = physics.ray_test_closest( eye, beyond, & player.body.handle ).hit;

	const Vector from = is_blocked ? eye - Vector( 0.f, 0.1f, 0.f ) : hand;
	if ( ! is_sling ) { return { from, direction * get_speed( item, charge ), 9.8f }; }

	// パチンコは、画面の真ん中に見えている所へ、まっすぐ飛ぶ。強く引くほど速い
	const auto seen = physics.ray_test_closest( eye, eye + direction * 60.f, & player.body.handle );
	const Vector to = eye + direction * ( std::max )( 1.5f, seen.hit ? seen.fraction * 60.f : 60.f ) - from;
	return { from, to * ( get_speed( item, charge ) / to.length() ), 0.f };
}

float get_distance( const Vector& a, const Vector& b, const Vector& p )
{
	const Vector d = b - a;
	const float length2 = d.dot( d );
	const float t = length2 > 1e-8f ? std::clamp( ( p - a ).dot( d ) / length2, 0.f, 1.f ) : 0.f;
	return ( a + d * t - p ).length();
}

std::optional< std::size_t > find_switch( const chase::Game& game, const Vector& a, const Vector& b )
{
	const Vector d = b - a;
	const float length = d.length();
	if ( length < 1e-5f ) { return std::nullopt; }

	for ( const auto& enemy : game.enemies )
	{
		if ( enemy.perception.downed ) { continue; }
		const Vector forward = enemy.transform.transform.forward();
		const bool is_from_behind = d.dot( forward ) / length > 0.2f;
		if ( is_from_behind && get_distance( a, b, robot::get_switch_position( enemy.transform.transform.get_position(), forward, enemy.body.size ) ) < robot::switch_radius ) { return enemy.index; }
	}
	return std::nullopt;
}

} // namespace blue_sky::ecs::throwing
