#include "PostureSystem.h"

#include <blue_sky/chase/ChaseLean.h>
#include <blue_sky/chase/ChaseRun.h>
#include <blue_sky/ecs/component/chase/ClimbComponent.h>
#include <blue_sky/ecs/SoundRequest.h>

#include <core/ecs/Entity.h>
#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void PostureSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;

	update_crouch( game );
	update_run( game );
	update_lean( game );
}

void PostureSystem::update_crouch( chase::Game& game ) const
{
	auto& run = game.run;
	auto& player = game.player;
	auto& enemies = game.enemies;

	// 左 Ctrl を押すたびに、しゃがむ・立つが切り替わる。走ろうとしたときと、隠れ場所に入ったときは立つ。当たりの形を替えると落ちる速さが消えるので、替えるのは足が着いているときだけ
	const bool can_change = run.end == ChaseRunComponent::End::None && player.hiding.phase == HidingComponent::Phase::None && player.fps.is_grounded;
	if ( player.input.crouch ) { player.posture.wants_crouch = ! player.posture.wants_crouch; }
	if ( ( player.input.run && player.input.forward && ! player.posture.stamina.is_exhausted ) || run.end != ChaseRunComponent::End::None || player.hiding.phase != HidingComponent::Phase::None ) { player.posture.wants_crouch = false; }
	if ( can_change && player.posture.wants_crouch ) { chase::set_crouched( * physics_manager_, player, true ); }
	else if ( can_change && player.posture.is_crouched )
	{
		// 頭の上がつかえている間は、立てない
		const Vector ppos = player.get_position();
		const auto* body = & player.body.handle;
		bool is_open = true;
		for ( const Vector& shift : { Vector( 0.f, 0.f, 0.f ), Vector( 0.27f, 0.f, 0.f ), Vector( -0.27f, 0.f, 0.f ), Vector( 0.f, 0.f, 0.27f ), Vector( 0.f, 0.f, -0.27f ) } )
		{
			is_open = is_open && ! physics_manager_->ray_test_closest( ppos + shift + Vector( 0.f, 0.5f, 0.f ), ppos + shift + Vector( 0.f, 1.65f, 0.f ), body ).hit;
		}
		if ( is_open ) { chase::set_crouched( * physics_manager_, player, false ); }
	}
	player.fps.can_sprint = ! player.posture.is_crouched;
	player.perceivable.is_traced_to_end = true;

	constexpr float crouch_time = 0.18f;
	const float dt = time_manager_->get_delta_time();
	player.posture.crouch = std::clamp( player.posture.crouch + ( player.posture.is_crouched ? dt : - dt ) / crouch_time, 0.f, 1.f );

	// 地上では、敵に上半身も見える（低い物の陰は、しゃがまないと隠れられない）。屋根の上は、これまでどおり足元だけで決める
	const bool is_high = player.get_position().y() > 2.f;

	// 動きで、見つかる距離と、気づかれる速さが変わる。もう見つかって追われている間は、止まっても見失ってもらえない
	constexpr float gain = 1.25f, calm_time = 0.4f;
	const bool is_chased = std::any_of( enemies.begin(), enemies.end(), [] ( const chase::Enemy& e ) { return e.alert.state == ai::AlertState::Alarmed; } );
	const auto* climb = player.entity->get_component< ClimbComponent >();
	const bool is_climbing = climb && climb->is_climbing;    // 立って歩くのと同じだけ目立つ
	auto exposure = chase_run::get_exposure( player.posture.is_crouched && ! is_climbing, player.posture.is_moving || is_climbing, player.posture.stamina.is_running );
	if ( is_chased ) { exposure = { ( std::max )( 1.f, exposure.range ), ( std::max )( 1.f, exposure.gain ) }; }
	auto& visibility = player.perceivable.visibility;
	visibility = ( std::max )( exposure.range, visibility - dt / calm_time );    // 目立つのはすぐ、止まって目立たなくなるのは少しずつ
	for ( auto& enemy : enemies )
	{
		const float distance = ( player.get_position() - enemy.transform.transform.get_position() ).length();
		enemy.alert.gain_per_sec = gain * exposure.gain * chase_run::get_distance_gain( distance / ( std::max )( 1.f, enemy.perception.cone.view_distance * visibility ) );
		if ( enemy.is_gatekeeper() && enemy.pursuit.has_just_seen( 0.1f ) ) { enemy.alert.gain_per_sec *= SentryComponent::notice_rate; }    // 姿を見たときだけ。足音なら、ほかのロボットと同じ

		// まだ気づいていない敵は、しばらく見つめてから決める。警戒している敵には、猶予は無い
		auto& timer = enemy.pursuit.notice_timer;
		const bool is_calm = enemy.alert.state == ai::AlertState::Unaware || enemy.alert.state == ai::AlertState::Suspicious;
		const bool is_sensed = enemy.pursuit.has_sensed && enemy.pursuit.since_detected < 0.1f;
		timer = ! is_calm ? 0.f : is_sensed ? timer + dt : ( std::max )( 0.f, timer - dt * 0.5f );    // 隠れても、すぐに出れば続きから
		const float notice_time = chase_run::get_notice_time( distance, enemy.is_gatekeeper() ) * ( enemy.pursuit.is_wary() ? chase_run::wary_notice_rate : 1.f );
		if ( is_calm && timer < notice_time )
		{
			enemy.alert.gain_per_sec = ( std::min )( enemy.alert.gain_per_sec, ( std::max )( 0.f, chase_run::notice_level - enemy.alert.awareness ) / ( std::max )( 0.001f, dt ) );
		}
	}

	player.perceivable.body_offset = Vector( 0.f, is_high ? 0.f : player.posture.is_crouched ? 0.65f : 1.3f, 0.f );
}

void PostureSystem::update_run( chase::Game& game ) const
{
	auto& run = game.run;
	auto& player = game.player;

	// 左 Shift を押している間だけ走る。前へ進むときだけで、しゃがんでいる・覗いている・けがをしている間は走れない
	const float dt = time_manager_->get_delta_time();
	const bool can_run = run.end == ChaseRunComponent::End::None && player.hiding.phase == HidingComponent::Phase::None && ! player.posture.is_crouched && player.health.get_wound() == HealthComponent::Wound::None && player.input.lean == 0 && std::abs( player.posture.lean ) < 0.2f;
	player.posture.stamina.update( can_run && player.input.run && player.input.forward, player.posture.is_moving, dt );
	player.fps.is_sprinting = player.posture.stamina.is_running;

	// 息の音 : 苦しいほど、速く大きい。走れるかどうかは、これで分かる
	if ( player.posture.breath_timer > 0.f ) { player.posture.breath_timer -= dt; }
	if ( run.end == ChaseRunComponent::End::None && player.posture.breath_timer <= 0.f && ( player.posture.stamina.is_exhausted || player.posture.stamina.breath < chase_run::panting_breath ) )
	{
		const float tired = player.posture.stamina.is_exhausted ? 1.f : 1.f - player.posture.stamina.breath / chase_run::panting_breath;
		player.posture.breath_count = ( player.posture.breath_count + 1 ) % 2;
		sound_request::play_at_volume( player.entity, player.posture.stamina.is_exhausted ? ( player.posture.breath_count ? "breath-hard-1" : "breath-hard-2" ) : ( player.posture.breath_count ? "breath-1" : "breath-2" ), 0.35f + 0.5f * tired );
		player.posture.breath_timer = 0.85f - 0.15f * tired;
	}
}

void PostureSystem::update_lean( chase::Game& game ) const
{
	auto& run = game.run;
	auto& player = game.player;

	// Q・E を押している間だけ、顔を左右へ出す。走っている間・空中・隠れている間はできない
	const float dt = time_manager_->get_delta_time();
	const bool can_lean = run.end == ChaseRunComponent::End::None && player.hiding.phase == HidingComponent::Phase::None && player.fps.is_grounded && ! player.posture.stamina.is_running;
	const float goal = can_lean ? static_cast< float >( player.input.lean ) : 0.f;

	// 顔が壁の中へ入らない所まで。前後と上下に少しずらした線でも確かめる（斜めの壁・角・低い軒）
	float limit = 1.f;
	const float direction = goal != 0.f ? goal : player.posture.lean;
	if ( direction != 0.f )
	{
		constexpr float length = chase_lean::side + chase_lean::wall_margin;
		const Vector forward( std::sin( player.fps.yaw ), 0.f, std::cos( player.fps.yaw ) );
		const Vector side = Vector( forward.z(), 0.f, -forward.x() ) * std::copysign( length, direction );
		const Vector eye = player.get_position() + Vector( 0.f, player.posture.get_eye_height(), 0.f );
		const auto* body = & player.body.handle;

		for ( const Vector& shift : { Vector( 0.f, 0.f, 0.f ), forward * 0.16f, forward * -0.16f, Vector( 0.f, 0.12f, 0.f ), Vector( 0.f, -0.2f, 0.f ) } )
		{
			const auto hit = physics_manager_->ray_test_closest( eye + shift, eye + shift + side, body );
			if ( hit.hit ) { limit = ( std::min )( limit, chase_lean::limit_from_hit( hit.fraction, length ) ); }
		}
	}

	// 反対側へ替えるときは、まっすぐを通ってから（壁の調べは、いま傾いている側にも効かせる）
	player.posture.lean = goal * player.posture.lean < 0.f ? chase_lean::step( player.posture.lean, 0.f, 1.f, dt ) : chase_lean::step( player.posture.lean, goal, limit, dt );
	player.fps.roll = - chase_lean::tilt * chase_lean::ease( player.posture.lean );    // 右へ覗くと、右へ傾く
}

} // namespace blue_sky::ecs
