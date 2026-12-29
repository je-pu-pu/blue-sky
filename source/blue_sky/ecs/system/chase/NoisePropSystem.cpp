#include "NoisePropSystem.h"

#include <blue_sky/DebugLog.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/chase/Throwing.h>
#include <blue_sky/ecs/component/chase/DebrisComponent.h>
#include <blue_sky/ecs/component/chase/NoisePropSize.h>
#include <blue_sky/ecs/component/chase/ThrownItemComponent.h>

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

void NoisePropSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	const float dt = time_manager_->get_delta_time();

	for ( auto& [ id, tuple ] : get_component_list() )
	{
		Prop prop{ get_entity_manager()->find( id ), * std::get< NoisePropComponent* >( tuple ), * std::get< core::ecs::TransformComponent* >( tuple ), * std::get< PerceivableComponent* >( tuple ) };

		prop.state.touch_timer = ( std::max )( 0.f, prop.state.touch_timer - dt );
		prop.state.noise_timer = ( std::max )( 0.f, prop.state.noise_timer - dt );
		if ( ! prop.state.is_held && ! prop.state.is_broken )
		{
			if ( game.is_playing() ) { touch( game, prop ); }
			if ( prop.state.is_moving ) { move( game, prop ); }
			if ( noise_prop::is_breakable( prop.state.kind ) && ! prop.state.is_broken && ! prop.state.is_moving && is_struck( prop ) ) { break_prop( game, prop ); }
		}

		// 鳴っている間だけ、敵が気づく。置いてあるだけの物は、見えても気にしない
		prop.perceivable.emitting_noise = prop.state.noise_timer > 0.f;
		prop.perceivable.is_hidden = ! prop.perceivable.emitting_noise;

		if ( ! prop.state.is_held && ! prop.state.is_broken )
		{
			core::math::Quaternion q;
			q.set_yaw_pitch_roll( prop.state.yaw, prop.state.roll, 0.f );
			prop.transform.transform.set_rotation( q );

			if ( auto* plant = prop.state.plant_id ? chase::find_transform( game, prop.state.plant_id ) : nullptr )
			{
				plant->transform.set_rotation( q );
				plant->transform.set_position( prop.transform.transform.get_position() + prop.transform.transform.up() * ( noise_prop::pot_height * 0.9f ) );
			}
		}
	}
}

void NoisePropSystem::touch( const chase::Game& game, Prop& prop ) const
{
	auto& player = game.player;
	if ( prop.state.touch_timer > 0.f || ! player.posture.is_moving || player.hiding.phase != HidingComponent::Phase::None ) { return; }
	if ( prop.state.kind != NoisePropComponent::Kind::Can && prop.state.is_moving ) { return; }

	const Vector position = prop.transform.transform.get_position();
	const Vector ppos = player.get_position();
	const bool is_running = player.posture.stamina.is_running;

	// ゆっくり歩けば避けやすく、走ると引っかけやすい。しゃがんだ体は低いので、窓辺の鉢の下をくぐれる
	const float height = player.posture.is_crouched ? 0.9f : 1.6f;
	if ( position.y() > ppos.y() + height || position.y() + noise_prop::get_height( prop.state.kind ) < ppos.y() - 0.05f ) { return; }
	const float reach = is_running ? 0.52f : player.posture.is_crouched ? 0.3f : 0.4f;
	Vector to = position - ppos;
	to.set_y( 0.f );
	if ( to.length() > reach ) { return; }

	prop.state.is_moving = true;
	prop.state.touch_timer = 0.5f;

	if ( prop.state.kind != NoisePropComponent::Kind::Can )
	{
		prop.state.velocity = prop.state.fall_direction * 1.1f + Vector( 0.f, 0.6f, 0.f );
		sound_request::play_at( prop.entity, "pot-tip", position );
		debug_log( "[追いかけっこ] 植木鉢か瓶に触れた" );
		return;
	}

	// 足の前から、外へ転がる
	const Vector forward( std::sin( player.fps.yaw ), 0.f, std::cos( player.fps.yaw ) );
	const Vector away = to.length() > 0.02f ? to * ( 1.f / to.length() ) : forward;
	prop.state.velocity = away * ( is_running ? 4.2f : player.posture.is_crouched ? 1.0f : 2.4f ) + Vector( 0.f, is_running ? 1.4f : 0.5f, 0.f );
	make_noise( prop, "can-kick", is_running ? 1.f : player.posture.is_crouched ? 0.4f : 0.75f, 0.3f, is_running ? 1.f : player.posture.is_crouched ? 0.4f : 0.7f );
	debug_log( "[追いかけっこ] 空き缶に触れた" );
}

void NoisePropSystem::move( chase::Game& game, Prop& prop ) const
{
	auto& state = prop.state;
	const float dt = time_manager_->get_delta_time();
	const bool  is_can = state.kind == NoisePropComponent::Kind::Can;
	const float radius = is_can ? noise_prop::can_radius : 0.f;    // 空き缶の原点は真ん中、植木鉢と瓶は底
	auto cast = [&] ( const Vector& from, const Vector& to ) { return physics_manager_->ray_test_closest( from, to, & game.player.body.handle ); };

	Vector position = prop.transform.transform.get_position();

	// 床の上か、落ちている途中か（落ちてきた物は、跳ね返って音が鳴るまで、床の上とは見なさない）
	const auto floor = cast( position + Vector( 0.f, 0.02f, 0.f ), position - Vector( 0.f, radius + 0.03f, 0.f ) );
	const bool is_on_floor = floor.hit && std::abs( state.velocity.y() ) < 0.7f && floor.normal.y() > 0.5f;
	if ( ! is_on_floor ) { state.velocity.set_y( state.velocity.y() - 9.8f * dt ); }

	const Vector step = state.velocity * dt;
	const float  length = step.length();
	if ( length > 1e-5f )
	{
		const Vector direction = step * ( 1.f / length );
		if ( const auto hit = cast( position, position + direction * ( length + radius ) ); hit.hit )
		{
			const float impact = - state.velocity.dot( hit.normal );
			position = hit.point + hit.normal * ( radius + 0.002f );

			if ( ! is_can ) { prop.transform.transform.set_position( position ); break_prop( game, prop ); return; }

			// 跳ね返る。当たるたびに、面に沿う勢いも弱まる
			if ( impact > 0.f ) { state.velocity += hit.normal * ( impact * ( impact > 1.f ? 1.4f : 1.f ) ); }
			if ( impact > 1.f ) { state.velocity = state.velocity * 0.65f; }
			if ( impact > 1.f ) { make_noise( prop, "can-hit", std::clamp( 0.5f + impact * 0.09f, 0.6f, 1.3f ), 0.35f, std::clamp( impact / 7.f, 0.3f, 1.f ) ); }
		}
		else { position += step; }
	}

	// 飛んでいる途中で壁の中に入った・下へ抜けた物は、戻しようが無いので止める
	if ( position.y() < -5.f ) { position = state.home; state.velocity = Vector( 0.f, 0.f, 0.f ); state.is_moving = false; }

	const float speed = std::hypot( state.velocity.x(), state.velocity.z() );
	if ( is_can )
	{
		if ( speed > 0.05f ) { state.yaw = std::atan2( state.velocity.x(), state.velocity.z() ); }
		state.roll += speed * dt / noise_prop::can_radius;

		if ( is_on_floor )
		{
			position.set_y( floor.point.y() + radius + 0.002f );
			state.velocity.set_y( 0.f );
			const float slowed = ( std::max )( 0.f, speed - 2.8f * dt );
			state.velocity = speed > 1e-4f ? state.velocity * ( slowed / speed ) : Vector( 0.f, 0.f, 0.f );
			if ( slowed > 0.5f )    // 転がる間、小さめの音が続く
			{
				if ( state.noise_timer <= 0.1f ) { state.noise_timer = 0.1f; prop.perceivable.noise_loudness = 0.5f; }
				sound_request::play( prop.entity, "can-roll", false, false );
			}
			if ( slowed <= 0.f ) { state.is_moving = false; }
		}
	}
	else { state.roll += 5.f * dt; }

	prop.transform.transform.set_position( position );
}

bool NoisePropSystem::is_struck( const Prop& prop ) const
{
	const Vector center = prop.transform.transform.get_position() + Vector( 0.f, noise_prop::get_height( prop.state.kind ) * 0.5f, 0.f );
	const float  radius = noise_prop::get_hit_radius( prop.state.kind );
	auto is_near = [&] ( const Vector& from, const Vector& to ) { return throwing::get_distance( from, to, center ) < radius; };
	bool result = false;

	get_entity_manager()->for_each< ThrownItemComponent, core::ecs::TransformComponent >( [&] ( core::ecs::EntityId, ThrownItemComponent& item, core::ecs::TransformComponent& t )
	{
		// 速い石は、同じフレームのうちに後ろの壁で跳ね返る。速度から逆算せず、動く前の位置を使う
		const Vector to = t.transform.get_position();
		if ( result || item.phase != ThrownItemComponent::Phase::Flying || ! is_near( item.last_position, to ) ) { return; }
		// 当たった所から、来た方へ落とす。通り過ぎた先に置いたままだと、1 つの石で隣の物まで割ってしまう
		const Vector way = to - item.last_position;
		const float length = way.length();
		const Vector direction = length > 0.001f ? way * ( 1.f / length ) : Vector( 0.f, 0.f, 0.f );
		const Vector point = item.last_position + direction * std::clamp( ( center - item.last_position ).dot( direction ) - radius, 0.f, length );
		item.velocity = direction * item.velocity.length();
		throwing::drop_after_hit( item );
		t.transform.set_position( point );
		item.last_position = point;
		result = true;
	} );
	get_entity_manager()->for_each< NoisePropComponent, core::ecs::TransformComponent >( [&] ( core::ecs::EntityId, NoisePropComponent& other, core::ecs::TransformComponent& t )
	{
		const Vector to = t.transform.get_position();
		if ( result || other.kind != NoisePropComponent::Kind::Can || ! other.is_moving || other.is_held || ! is_near( to - other.velocity * time_manager_->get_delta_time(), to ) ) { return; }
		other.velocity = other.velocity * 0.3f;
		result = true;
	} );

	if ( result ) { debug_log( "[追いかけっこ] 植木鉢か瓶に当てて割った" ); }
	return result;
}

void NoisePropSystem::break_prop( chase::Game& game, Prop& prop ) const
{
	auto& state = prop.state;
	const Vector position = prop.transform.transform.get_position();

	state.is_broken = true;
	state.is_moving = false;
	make_noise( prop, state.kind == NoisePropComponent::Kind::Bottle ? "bottle-break" : "pot-break", 1.6f, 0.6f, 1.f );

	// 見た目だけ消す。音は割れた所から聞こえるので、位置は動かさない
	prop.transform.scale = Vector( 0.001f, 0.001f, 0.001f );
	if ( auto* plant = state.plant_id ? chase::find_transform( game, state.plant_id ) : nullptr )
	{
		plant->transform.set_position( position + Vector( 0.f, 0.02f, 0.f ) );    // 草は、横倒しになって残る
		core::math::Quaternion q;
		q.set_yaw_pitch_roll( state.yaw, 1.45f, 0.f );
		plant->transform.set_rotation( q );
	}

	const float count = static_cast< float >( state.shards.size() );
	for ( std::size_t i = 0; i < state.shards.size(); ++i )
	{
		auto* shard = game.entity_manager.find( state.shards[ i ] );
		if ( ! shard ) { continue; }
		const float angle = 6.2831853f * ( static_cast< float >( i ) + 0.3f * static_cast< float >( i % 3 ) ) / count;
		const float speed = 0.9f + 0.5f * static_cast< float >( ( i * 7 ) % 4 );
		auto* debris = shard->get_component< DebrisComponent >();
		debris->velocity = Vector( std::sin( angle ) * speed, 1.6f + 0.4f * static_cast< float >( i % 3 ), std::cos( angle ) * speed );
		debris->yaw = angle;
		debris->spin = 6.f + 3.f * static_cast< float >( i % 4 );
		debris->is_moving = true;
		shard->get_component< core::ecs::TransformComponent >()->transform.set_position( position + Vector( 0.f, 0.06f, 0.f ) );
	}
}

void NoisePropSystem::make_noise( Prop& prop, const char_t* sound, float loudness, float time, float volume ) const
{
	prop.state.noise_timer = ( std::max )( prop.state.noise_timer, time );
	prop.perceivable.noise_loudness = loudness;
	sound_request::play_at_volume( prop.entity, sound, volume );
}

} // namespace blue_sky::ecs
