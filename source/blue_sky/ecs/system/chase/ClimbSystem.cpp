#include "ClimbSystem.h"

#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/component/chase/RideComponent.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

namespace
{

constexpr float stand_height = 1.65f, crouch_height = 0.95f;

} // namespace

void ClimbSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;
	auto* climb = player.entity->get_component< ClimbComponent >();
	if ( ! climb ) { return; }

	const auto wound = player.health.get_wound();
	if ( ! climb->is_climbing )
	{
		const auto* ride = player.entity->get_component< RideComponent >();
		const bool can_start = game.is_playing() && player.input.jump && player.fps.is_grounded && player.hiding.phase == HidingComponent::Phase::None && ! player.tool.carried && ! ( ride && ride->line ) && wound != HealthComponent::Wound::Deep;
		const auto ledge = can_start ? find_ledge( game ) : std::nullopt;
		if ( ! ledge ) { return; }

		climb->is_climbing = true;
		climb->from = player.get_position();
		climb->to = * ledge;
		climb->time = ClimbComponent::get_time( ledge->y() - climb->from.y(), wound != HealthComponent::Wound::None );
		climb->clock = 0.f;
		player.tool.is_charging = false;
		player.tool.charge = 0.f;
		sound_request::play( player.entity, "climb" );
	}
	player.input.jump = false;

	const float previous = climb->clock / climb->time;
	climb->clock += time_manager_->get_delta_time();
	const float t = ( std::min )( 1.f, climb->clock / climb->time );
	if ( previous < 0.5f && t >= 0.5f ) { sound_request::play( player.entity, "climb" ); }    // もう一度、体を引き上げる

	// 2 回に分けて体を引き上げ、縁を越えてから、前へ出る
	const float up = ( std::min )( 1.f, t / 0.8f );
	const float forward = std::clamp( ( t - 0.7f ) / 0.3f, 0.f, 1.f );
	Vector p = climb->from + ( climb->to - climb->from ) * ( forward * forward * ( 3.f - 2.f * forward ) );
	p.set_y( climb->from.y() + ( climb->to.y() - climb->from.y() + 0.03f ) * ( up - std::sin( up * 12.566371f ) / 12.566371f ) );

	const bool is_over = t >= 1.f || ! game.is_playing();
	if ( t >= 0.75f && ! player.posture.is_crouched && physics_manager_->ray_test_closest( climb->to + Vector( 0.f, 0.1f, 0.f ), climb->to + Vector( 0.f, stand_height, 0.f ), & player.body.handle ).hit )
	{
		player.posture.wants_crouch = true;    // 天井の低い所へは、しゃがんで入る
		chase::set_crouched( * physics_manager_, player, true );
	}
	chase::teleport( player, p );
	player.fps.fall_speed = 0.f;
	player.posture.prev_position = p;    // 歩いたことにしない
	player.posture.roof_noise_radius = ( std::max )( player.posture.roof_noise_radius, ClimbComponent::noise_radius );
	player.posture.noise_sound = "climb";
	player.posture.noise_cause = "よじ登る音を聞かれた";
	if ( is_over ) { climb->is_climbing = false; }
}

std::optional< Vector > ClimbSystem::find_ledge( const chase::Game& game ) const
{
	const auto& player = game.player;
	const auto* body = & player.body.handle;
	const Vector feet = player.get_position();
	const Vector forward( std::sin( player.fps.yaw ), 0.f, std::cos( player.fps.yaw ) );
	auto is_blocked = [&] ( const Vector& from, const Vector& to ) { return physics_manager_->ray_test_closest( from, to, body ).hit; };

	// 上の床を、手の届く高さから真下へ探す。壁の中から始まる線は、その壁には当たらない（＝高すぎて届かない）
	auto find_top = [&] ( const Vector& at ) -> std::optional< float >
	{
		const auto hit = physics_manager_->ray_test_closest( at + Vector( 0.f, ClimbComponent::max_height + 0.02f, 0.f ), at + Vector( 0.f, ClimbComponent::min_height, 0.f ), body );
		if ( ! hit.hit || hit.normal.y() < 0.8f ) { return std::nullopt; }
		return hit.point.y();
	};

	for ( const float distance : { 0.45f, 0.65f, 0.85f } )
	{
		const Vector edge = feet + forward * distance, stand = edge + forward * 0.28f;
		const auto top = find_top( edge ), behind = find_top( stand );
		if ( ! top || ! behind || std::abs( * top - * behind ) > 0.06f ) { continue; }    // 薄い板の上には立てない

		// ロボットの頭には登らない
		if ( std::any_of( game.enemies.begin(), game.enemies.end(), [&] ( const chase::Enemy& e ) { const Vector to = e.transform.transform.get_position() - stand; return std::hypot( to.x(), to.z() ) < 0.8f && std::abs( to.y() ) < 3.f; } ) ) { continue; }

		const Vector goal( stand.x(), * top, stand.z() );
		const Vector above( feet.x(), * top + 0.3f, feet.z() );
		if ( is_blocked( feet + Vector( 0.f, 0.3f, 0.f ), above + Vector( 0.f, 0.4f, 0.f ) ) ) { return std::nullopt; }    // 頭の上がふさがっている
		if ( is_blocked( above, Vector( goal.x(), above.y(), goal.z() ) ) || is_blocked( goal + Vector( 0.f, 0.05f, 0.f ), goal + Vector( 0.f, crouch_height, 0.f ) ) ) { continue; }
		return goal;
	}
	return std::nullopt;
}

} // namespace blue_sky::ecs
