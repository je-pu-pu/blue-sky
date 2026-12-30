#include "ThrownItemSystem.h"

#include <blue_sky/chase/ChaseDust.h>
#include <blue_sky/chase/ChaseSmoke.h>
#include <blue_sky/chase/ChaseSparks.h>
#include <blue_sky/DebugLog.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/chase/Throwing.h>
#include <blue_sky/ecs/component/ParticleEffectComponent.h>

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
using Phase = ThrownItemComponent::Phase;

namespace
{

core::ecs::EntityId create_effect( core::ecs::EntityManager& manager, const Vector& position, const effect::ParticleEffectSetting& setting )
{
	auto* entity = manager.create_entity();
	auto* transform = entity->add_component< core::ecs::TransformComponent >();
	transform->transform.set_identity();
	transform->transform.set_position( position );
	entity->add_component< ParticleEffectComponent >()->setting = & setting;
	return static_cast< core::ecs::EntityId >( entity->get_id() );
}

} // namespace

void ThrownItemSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	const float dt = time_manager_->get_delta_time();

	for ( auto& [ id, tuple ] : get_component_list() )
	{
		Item item{ get_entity_manager()->find( id ), * std::get< ThrownItemComponent* >( tuple ), * std::get< core::ecs::TransformComponent* >( tuple ), * std::get< PerceivableComponent* >( tuple ) };
		auto& state = item.state;

		state.noise_timer = ( std::max )( 0.f, state.noise_timer - dt );
		if ( state.phase != Phase::Rest )
		{
			state.timer -= dt;
			if ( state.phase == Phase::Flying ) { fly( game, item ); }
			else if ( state.item == ChaseItem::Firework ) { run_firework( game, item ); }
			if ( state.timer <= 0.f && state.phase != Phase::Rest ) { rest( item ); }

			core::math::Quaternion q;
			const bool is_lying = state.item == ChaseItem::Firework && state.phase == Phase::Live;
			q.set_yaw_pitch_roll( is_lying ? state.spin : state.yaw, is_lying ? 0.f : state.spin, 0.f );
			item.transform.transform.set_rotation( q );
		}

		item.perceivable.emitting_noise = state.noise_timer > 0.f;
		item.perceivable.is_hidden = ! item.perceivable.emitting_noise;
	}

	update_smoke( game );
}

void ThrownItemSystem::rest( Item& item ) const
{
	item.state.phase = Phase::Rest;
	item.state.noise_timer = 0.f;
	item.state.effect.reset();
	item.transform.transform.set_position( Vector( 0.f, -1000.f, 0.f ) );
}

void ThrownItemSystem::fly( chase::Game& game, Item& item ) const
{
	auto& state = item.state;
	const float dt = time_manager_->get_delta_time();
	constexpr float radius = 0.045f;

	state.velocity.set_y( state.velocity.y() - state.gravity * dt );
	state.spin += 11.f * dt;

	Vector position = item.transform.transform.get_position();
	state.last_position = position;
	const Vector step = state.velocity * dt;
	const float length = step.length();
	if ( length < 1e-6f ) { return; }
	const Vector direction = step * ( 1.f / length );
	const auto hit = physics_manager_->ray_test_closest( position, position + direction * ( length + radius ), & game.player.body.handle );
	const Vector next = hit.hit ? hit.point + hit.normal * ( radius + 0.002f ) : position + step;

	if ( state.item == ChaseItem::Slingshot && hit_enemy( game, item, position, next ) ) { return; }
	item.transform.transform.set_position( next );
	if ( next.y() < -5.f ) { rest( item ); return; }
	if ( ! hit.hit ) { return; }

	const float impact = - state.velocity.dot( hit.normal );
	const bool is_floor = hit.normal.y() > 0.5f;
	if ( is_floor && state.item == ChaseItem::Firework ) { begin_firework( game, item ); return; }
	if ( is_floor && state.item == ChaseItem::Smoke )    { begin_smoke( game, item ); return; }

	// 跳ね返る
	const bool is_stone = state.item == ChaseItem::Slingshot, is_shot = is_stone && state.bounces == 0;    // 撃った石が初めに当たったときは、勢いのほとんどを失う（手元まで跳ね返さない）
	state.velocity = ( state.velocity + hit.normal * ( ( std::max )( 0.f, impact ) * ( is_shot ? 1.15f : 1.4f ) ) ) * ( is_shot ? 0.3f : is_stone ? 0.45f : 0.5f );
	if ( ! is_stone ) { return; }

	state.gravity = 9.8f;    // まっすぐ飛ぶのは、何かに当たるまで
	if ( ++state.bounces == 1 )
	{
		state.noise_timer = 0.35f;
		item.perceivable.noise_loudness = 0.6f;    // 6m。空き缶より静か
		create_effect( game.entity_manager, next, chase_dust::get_setting() );
	}
	if ( impact > 1.f ) { sound_request::play_at_volume( item.entity, "stone-hit", std::clamp( impact / 14.f, 0.25f, 1.f ) ); }
	if ( is_floor && state.velocity.length() < 1.f )
	{
		state.phase = Phase::Live;    // しばらく落ちたまま残って、消える
		state.timer = 2.f;
	}
}

bool ThrownItemSystem::hit_enemy( chase::Game& game, Item& item, const Vector& from, const Vector& to ) const
{
	auto& state = item.state;
	if ( state.bounces > 0 ) { return false; }    // 跳ね返った石では止まらない

	chase::Enemy* struck = nullptr;
	for ( auto& enemy : game.enemies )
	{
		if ( enemy.perception.downed ) { continue; }
		const Vector feet = enemy.transform.transform.get_position();
		for ( const float y : { 0.3f, 0.65f, 1.f, 1.45f } ) { if ( throwing::get_distance( from, to, feet + Vector( 0.f, y, 0.f ) ) < ( y > 1.2f ? 0.22f : 0.34f ) ) { struck = & enemy; } }
	}

	// 斜め横から狙うと、スイッチより先に体へ触れることがある。そのまま進めばスイッチに届くなら、押したことにする（狙いの印と食い違わせない）
	auto index = throwing::find_switch( game, from, to );
	if ( const Vector step = to - from; ! index && struck && step.length() > 0.f )
	{
		constexpr float body_depth = 0.7f;
		index = throwing::find_switch( game, from, to + step * ( body_depth / step.length() ) );
		if ( index && & game.enemies[ * index ] != struck ) { index.reset(); }
	}

	if ( index )
	{
		auto& enemy = game.enemies[ * index ];
		sound_request::play_at( item.entity, "switch", enemy.transform.transform.get_position() + Vector( 0.f, 1.f, 0.f ) );
		chase::neutralize( enemy );
		debug_log( "[追いかけっこ] パチンコで背中のスイッチを押した" );
	}
	else if ( struck )
	{
		// 体に当たると、飛んできた方を調べに来る
		sound_request::play_at( item.entity, "robot-clang", struck->transform.transform.get_position() + Vector( 0.f, 1.f, 0.f ) );
		if ( struck->alert.state != ai::AlertState::Alarmed ) { chase::investigate( * struck, state.thrown_from ); }
		debug_log( "[追いかけっこ] 石がロボットの体にはじかれた" );
	}
	else { return false; }

	throwing::drop_after_hit( state );
	return true;
}

void ThrownItemSystem::begin_firework( chase::Game& game, Item& item ) const
{
	auto& state = item.state;
	state.phase = Phase::Live;
	state.timer = state.noise_timer = chase_sparks::run_time;
	item.perceivable.noise_loudness = 2.5f;    // 遠くまで届く
	const Vector position = item.transform.transform.get_position();
	state.effect = create_effect( game.entity_manager, position, chase_sparks::get_trail_setting() );
	sound_request::play_at( item.entity, "firework", position );
}

void ThrownItemSystem::run_firework( chase::Game& game, Item& item ) const
{
	auto& state = item.state;
	const float dt = time_manager_->get_delta_time();
	Vector position = item.transform.transform.get_position();

	if ( state.timer <= 0.f )
	{
		create_effect( game.entity_manager, position + Vector( 0.f, 0.15f, 0.f ), chase_sparks::get_burst_setting() );    // 最後に「パン！」
		return;
	}

	const float t = chase_sparks::run_time - state.timer;
	state.spin += 34.f * dt;
	state.yaw += ( 5.5f * std::sin( t * 7.3f ) + 4.f * std::sin( t * 12.7f + 1.f ) ) * dt;

	const Vector direction( std::sin( state.yaw ), 0.f, std::cos( state.yaw ) );
	const Vector up( 0.f, 0.12f, 0.f );
	const Vector next = position + direction * ( 2.4f * dt );
	const bool is_wall = physics_manager_->ray_test_closest( position + up, position + up + direction * 0.25f, & game.player.body.handle ).hit;
	const auto floor = physics_manager_->ray_test_closest( next + up, next - Vector( 0.f, 0.2f, 0.f ), & game.player.body.handle );
	if ( is_wall || ! floor.hit ) { state.yaw += 2.4f; }    // 壁や屋根の縁で、向きを変える
	else { position = floor.point + Vector( 0.f, 0.03f, 0.f ); }
	item.transform.transform.set_position( position );

	sound_request::move( item.entity, "firework", position );
	if ( auto* transform = state.effect ? chase::find_transform( game, * state.effect ) : nullptr ) { transform->transform.set_position( position ); }
}

void ThrownItemSystem::begin_smoke( chase::Game& game, Item& item ) const
{
	auto& player = game.player;
	const Vector land = item.transform.transform.get_position() + Vector( 0.f, chase_smoke::height, 0.f );
	chase::find_transform( game, game.stage.smoke_id )->transform.set_position( land );
	player.tool.smoke_timer = 5.f;

	// 遮る球は 1 つだけなので、前の煙は薄れさせる
	auto* last = player.tool.smoke_effect ? game.entity_manager.find( * player.tool.smoke_effect ) : nullptr;
	if ( last ) { last->get_component< ParticleEffectComponent >()->fade_time = 0.6f; }
	player.tool.smoke_effect = create_effect( game.entity_manager, land, chase_smoke::get_setting() );
	game.entity_manager.find( * player.tool.smoke_effect )->get_component< ParticleEffectComponent >()->ignored_entity = static_cast< core::ecs::EntityId >( player.entity->get_id() );

	sound_request::play_at( item.entity, "smoke", land );
	rest( item );
}

void ThrownItemSystem::update_smoke( chase::Game& game ) const
{
	// 効き目が切れたら、視線を遮らないように地下へ退ける
	auto& timer = game.player.tool.smoke_timer;
	if ( timer <= 0.f ) { return; }
	timer -= time_manager_->get_delta_time();
	if ( timer <= 0.f ) { chase::find_transform( game, game.stage.smoke_id )->transform.set_position( Vector( 0.f, -1000.f, 0.f ) ); }
}

} // namespace blue_sky::ecs
