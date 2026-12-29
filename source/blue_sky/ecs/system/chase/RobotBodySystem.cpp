#include "RobotBodySystem.h"

#include <blue_sky/chase/ChaseBurst.h>
#include <blue_sky/ecs/chase/RobotLook.h>
#include <blue_sky/ecs/component/chase/ThrowAimComponent.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void RobotBodySystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& enemies = game.enemies;

	// 倒れた敵 : 崩れるように沈む。起きるときは戻る
	for ( auto& enemy : enemies )
	{
		const Vector goal = enemy.perception.downed ? Vector( enemy.body.size.x() * 1.6f, 0.4f, enemy.body.size.z() * 2.f ) : enemy.body.size;
		auto& scale = enemy.transform.scale;
		scale = scale + ( goal - scale ) * ( std::min )( 1.f, time_manager_->get_delta_time() * 12.f );
	}

	for ( auto& enemy : enemies ) { update_enemy( game, enemy ); }
}

void RobotBodySystem::update_enemy( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& player = game.player;

	const float dt = time_manager_->get_delta_time();
	const auto* body = & enemy.transform;
	const Vector feet    = body->transform.get_position();
	const Vector forward = body->transform.forward();
	const Vector right( forward.z(), 0.f, -forward.x() );
	const float  yaw  = std::atan2( forward.x(), forward.z() );
	const float  rise = body->scale.y() / robot::body_size.y();    // 倒れると、体と一緒に沈む

	// 腕 : 狙う間、時間をかけて上がる。狙いを外すと下がる
	const float t = std::clamp( enemy.gun.aim_timer / chase_burst::arm_time, 0.f, 1.f );
	enemy.body.arm = enemy.gun.is_aiming ? ( std::max )( enemy.body.arm - dt * 2.f, t * t * ( 3.f - 2.f * t ) ) : ( std::max )( 0.f, enemy.body.arm - dt * ( enemy.gun.recoil > 0.f ? 0.3f : 1.8f ) );
	enemy.gun.recoil = ( std::max )( 0.f, enemy.gun.recoil - dt * 3.f );
	if ( enemy.gun.bullet_timer > 0.f ) { enemy.gun.bullet_timer -= dt; }

	/// 箱を、中心・向き（pitch は下向きが正）で置く。box-1x1x1 は底面が原点なので、その分ずらす
	auto place = [&] ( std::size_t part_index, const Vector& center, float part_yaw, float pitch )
	{
		auto& part = enemy.body.parts[ part_index ];
		auto* transform = chase::find_transform( game, part.entity_id );
		core::math::Quaternion q;
		q.set_yaw_pitch_roll( part_yaw, pitch, 0.f );
		const Vector up( std::sin( pitch ) * std::sin( part_yaw ), std::cos( pitch ), std::sin( pitch ) * std::cos( part_yaw ) );
		transform->transform.set_rotation( q );
		transform->transform.set_position( center - up * ( part.size.y() * 0.5f ) );
	};
	const auto& parts = enemy.body.parts;
	const Vector& size = enemy.body.size;
	auto direction = [] ( float a, float pitch ) { return Vector( std::sin( a ) * std::cos( pitch ), - std::sin( pitch ), std::cos( a ) * std::cos( pitch ) ); };

	// 首 : 状態ごとに見方が変わる。気づいた方へは、体より先に首が向く
	const auto  state = enemy.alert.state;
	const bool  is_down = enemy.perception.downed;
	enemy.body.clock += dt;
	const Vector to_known = ( state == ai::AlertState::Alarmed && enemy.perception.target_visible ? player.get_position() : enemy.perception.last_seen_position ) - feet;
	const float  known_yaw = std::clamp( std::remainder( std::atan2( to_known.x(), to_known.z() ) - yaw, 6.28318531f ), -1.3f, 1.3f );
	float head_goal = 0.3f * std::sin( enemy.body.clock * 0.9f ), head_speed = 1.5f, ready_goal = 0.f, lean_goal = 0.f;
	switch ( state )
	{
	case ai::AlertState::Suspicious: head_goal = known_yaw; head_speed = 5.f; break;
	case ai::AlertState::Searching:  head_goal = 0.95f * std::sin( enemy.body.clock * 3.2f ); head_speed = 6.f; ready_goal = 0.30f; lean_goal = 0.05f; break;
	case ai::AlertState::Alarmed:    head_goal = known_yaw; head_speed = 9.f; ready_goal = 0.22f; lean_goal = 0.13f; break;
	default: break;
	}
	if ( ! enemy.gun.is_armed && state == ai::AlertState::Alarmed ) { ready_goal = 0.8f; }    // 銃が無いので、両手を伸ばして捕まえに来る
	if ( is_down ) { head_goal = 0.5f; ready_goal = 0.f; lean_goal = 0.22f; }
	enemy.body.head_yaw += std::clamp( head_goal - enemy.body.head_yaw, -head_speed * dt, head_speed * dt );
	enemy.body.ready    += std::clamp( ready_goal - enemy.body.ready, -1.5f * dt, 1.5f * dt );
	enemy.body.lean     += std::clamp( lean_goal - enemy.body.lean, -0.6f * dt, 0.6f * dt );

	const float  head_yaw = yaw + enemy.body.head_yaw, head_pitch = is_down ? 0.6f : enemy.body.lean * 1.2f;
	const Vector look = direction( head_yaw, head_pitch ), look_right( std::cos( head_yaw ), 0.f, - std::sin( head_yaw ) );
	const Vector head = feet + Vector( 0.f, 1.46f * rise, 0.f ) + forward * enemy.body.lean;
	place( 0, head, head_yaw, head_pitch );

	// 灯 : 色と光り方で状態を示す。探している間は、目の光が左右に走る
	float power = 0.55f;
	switch ( state )
	{
	case ai::AlertState::Suspicious: power = 0.65f + 0.35f * std::sin( enemy.body.clock * 5.f ); break;
	case ai::AlertState::Searching:  power = 1.f; break;
	case ai::AlertState::Alarmed:    power = 1.2f; break;
	default: break;
	}
	const float beacon = state == ai::AlertState::Alarmed ? ( std::fmod( enemy.body.clock * 5.f, 1.f ) < 0.55f ? 1.5f : 0.25f ) : state == ai::AlertState::Searching ? 0.8f + 0.4f * std::sin( enemy.body.clock * 6.4f ) : power;
	enemy.body.lamp_power[ 0 ] = is_down ? 0.f : power;
	enemy.body.lamp_power[ 1 ] = is_down ? 0.f : beacon;
	enemy.body.lamp_power[ 2 ] = is_down ? 0.f : power;
	const float eye_shift = state == ai::AlertState::Searching ? 0.09f * std::sin( enemy.body.clock * 9.f ) : 0.f;
	chase::find_transform( game, enemy.body.parts[ 1 ].entity_id )->scale = Vector( state == ai::AlertState::Searching ? 0.12f : state == ai::AlertState::Alarmed ? 0.32f : 0.26f, state == ai::AlertState::Alarmed ? 0.11f : 0.07f, 0.06f );
	enemy.body.lamp_position[ 0 ] = head + look * ( parts[ 0 ].size.z() * 0.5f + 0.01f ) + look_right * eye_shift + Vector( 0.f, 0.03f, 0.f );
	enemy.body.lamp_position[ 1 ] = head + Vector( 0.f, parts[ 0 ].size.y() * 0.5f + 0.06f, 0.f );
	enemy.body.lamp_position[ 2 ] = feet + forward * ( size.z() * 0.5f + 0.01f ) + Vector( 0.f, 1.05f * rise, 0.f );
	place( 1, enemy.body.lamp_position[ 0 ], head_yaw, head_pitch );
	place( 5, enemy.body.lamp_position[ 1 ], head_yaw, 0.f );
	place( 6, enemy.body.lamp_position[ 2 ], yaw, 0.f );

	// 背中のスイッチ : 押されると引っ込んで消える。石が当たる道で狙うと、明るく光る
	{
		const auto* aim = player.entity->get_component< ThrowAimComponent >();
		const bool is_aimed = aim && aim->target == enemy.index;
		enemy.body.button += std::clamp( ( is_down ? 1.f : 0.f ) - enemy.body.button, -4.f * dt, 14.f * dt );
		const Vector back = feet - forward * ( body->scale.z() * 0.5f ) + Vector( 0.f, 0.92f * rise, 0.f );
		place( 7, back - forward * 0.012f, yaw, 0.f );

		auto& part = enemy.body.parts[ 8 ];
		if ( auto* button = chase::find_transform( game, part.entity_id ) )
		{
			core::math::Quaternion q;
			q.set_yaw_pitch_roll( yaw, 0.f, 0.f );
			button->transform.set_rotation( q );
			button->transform.set_position( back - forward * 0.03f );
			button->scale = Vector( part.size.x(), part.size.y() * ( std::max )( 0.3f, rise ), part.size.z() * ( 1.f - 0.75f * enemy.body.button ) );
		}
		const float p = is_down ? 0.35f : is_aimed ? 2.6f + 0.8f * std::sin( enemy.body.clock * 16.f ) : 1.15f + 0.35f * std::sin( enemy.body.clock * 3.f );
		if ( auto* shader = graphics_manager_->resolve_shader( part.shader ) ) { shader->set_color( "color", core::Color( 1.25f * p, 0.13f * p + ( is_aimed ? 0.35f : 0.f ), 0.10f * p, 1.f ) ); }
	}

	const Vector lamp = robot::get_lamp_color( state, enemy.pursuit.is_wary() );
	constexpr std::size_t lamp_parts[] = { 1, 5, 6 };
	for ( std::size_t i = 0; i < 3; ++i )
	{
		const float p = 0.12f + 1.6f * enemy.body.lamp_power[ i ], white = 0.25f * enemy.body.lamp_power[ i ];
		if ( auto* shader = graphics_manager_->resolve_shader( enemy.body.parts[ lamp_parts[ i ] ].shader ) ) { shader->set_color( "color", core::Color( lamp.x() * p + white, lamp.y() * p + white, lamp.z() * p + white, 1.f ) ); }
	}

	// 左腕 : 歩くと振る。探す・追う間は、少し前に構える
	constexpr float hanging = 1.45f;    // 腕を下げた角度
	const float swing = 0.45f * std::sin( enemy.footing.walked * 2.2f ) * enemy.footing.walk_speed;
	const float  spread = enemy.is_gatekeeper() ? 0.7f * enemy.body.ready : 0.f;    // 門番は、両腕を広げて立ちふさがる
	const Vector left_shoulder = feet - right * ( ( size.x() + parts[ 2 ].size.x() ) * 0.5f + 0.015f ) + forward * ( enemy.body.lean * 0.6f ) + Vector( 0.f, 1.12f * rise, 0.f );
	const float left_pitch = hanging + swing - enemy.body.ready * 1.2f;
	const float  left_length = parts[ 2 ].size.z();
	place( 2, left_shoulder + direction( yaw - spread, left_pitch ) * ( left_length * 0.42f ), yaw - spread, left_pitch );
	if ( parts.size() > 9 ) { place( 9, left_shoulder + direction( yaw - spread, left_pitch ) * ( left_length * 0.92f ), yaw - spread, left_pitch ); }

	const Vector shoulder = feet + right * ( ( size.x() + parts[ 3 ].size.x() ) * 0.5f + 0.02f ) + forward * ( enemy.body.lean * 0.6f ) + Vector( 0.f, 1.14f * rise, 0.f );
	const Vector to = ( enemy.gun.is_aiming ? enemy.gun.aim_point : player.get_position() + Vector( 0.f, 1.1f, 0.f ) ) - shoulder;
	const float  aim_yaw   = std::atan2( to.x(), to.z() );
	const float  aim_pitch = - std::atan2( to.y(), std::hypot( to.x(), to.z() ) );
	const float  turn      = std::remainder( aim_yaw - yaw, 6.28318531f );
	const float  raised    = ( std::max )( enemy.body.arm, enemy.body.ready );    // 狙う前から、警戒していると少し持ち上げている
	const float  arm_yaw   = yaw + ( std::abs( turn ) < 1.2f ? turn : 0.f ) * enemy.body.arm + spread;
	const float  arm_pitch = hanging - swing * ( 1.f - raised ) + ( aim_pitch - hanging ) * raised - 0.5f * enemy.gun.recoil * enemy.gun.recoil;
	const Vector along = direction( arm_yaw, arm_pitch );
	place( 3, shoulder + along * ( parts[ 3 ].size.z() * 0.426f ), arm_yaw, arm_pitch );
	place( 4, shoulder + along * ( enemy.gun.is_armed ? 0.80f : parts[ 3 ].size.z() * 0.92f ), arm_yaw, arm_pitch );
	enemy.gun.muzzle = shoulder + along * 1.08f;
}

} // namespace blue_sky::ecs
