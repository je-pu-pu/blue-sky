#include "BellSystem.h"

#include <blue_sky/DebugLog.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/chase/BellWave.h>
#include <blue_sky/ecs/chase/Throwing.h>
#include <blue_sky/ecs/component/HaloComponent.h>
#include <blue_sky/ecs/component/chase/NoisePropComponent.h>
#include <blue_sky/ecs/component/chase/ThrownItemComponent.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void BellSystem::update()
{
	const float dt = time_manager_->get_delta_time();
	auto* manager = get_entity_manager();

	for ( auto& [ id, tuple ] : get_component_list() )
	{
		auto& bell = * std::get< BellComponent* >( tuple );
		auto& transform = * std::get< core::ecs::TransformComponent* >( tuple );
		auto& perceivable = * std::get< PerceivableComponent* >( tuple );
		auto* entity = manager->find( id );
		const Vector center = transform.transform.get_position() - Vector( 0.f, BellComponent::drop * bell.size, 0.f );

		bell.noise_timer = ( std::max )( 0.f, bell.noise_timer - dt );
		bell.cooldown = ( std::max )( 0.f, bell.cooldown - dt );
		bell.ring_age = ( std::min )( BellComponent::silent, bell.ring_age + dt );

		// 飛んでいる物は、このフレームに動いた後の所にある
		manager->for_each< ThrownItemComponent, core::ecs::TransformComponent >( [&] ( core::ecs::EntityId, ThrownItemComponent& item, core::ecs::TransformComponent& t )
		{
			const Vector to = t.transform.get_position();
			if ( item.phase == ThrownItemComponent::Phase::Flying && strike( bell, entity, center, to - item.velocity * dt, to ) ) { throwing::drop_after_hit( item ); }
		} );
		manager->for_each< NoisePropComponent, core::ecs::TransformComponent >( [&] ( core::ecs::EntityId, NoisePropComponent& prop, core::ecs::TransformComponent& t )
		{
			const Vector to = t.transform.get_position();
			if ( prop.is_moving && ! prop.is_held && strike( bell, entity, center, to - prop.velocity * dt, to ) ) { prop.velocity = prop.velocity * -0.25f; }
		} );

		perceivable.emitting_noise = bell.noise_timer > 0.f;
		perceivable.is_hidden = ! perceivable.emitting_noise;
		perceivable.noise_loudness = bell.loudness;

		// 振り子のように揺れて、だんだん止まる
		const float rate = 6.2831853f / bell.period;
		bell.swing_velocity += ( - rate * rate * bell.swing - 0.55f * bell.swing_velocity ) * dt;
		bell.swing += bell.swing_velocity * dt;
		core::math::Quaternion q;
		q.set_yaw_pitch_roll( bell.yaw, bell.swing, 0.f );
		transform.transform.set_rotation( q );

		if ( auto* halo = entity->get_component< HaloComponent >() ) { halo->power = bell_wave::get_glow( bell ); }
	}
}

bool BellSystem::strike( BellComponent& bell, core::ecs::Entity* entity, const Vector& center, const Vector& from, const Vector& to ) const
{
	if ( bell.cooldown > 0.f || throwing::get_distance( from, to, center ) > BellComponent::radius * bell.size ) { return false; }

	const Vector direction = to - from;
	constexpr float swing_angle = 0.8f;    // 振れる角度 (rad)
	const float side = direction.x() * std::sin( bell.yaw ) + direction.z() * std::cos( bell.yaw );
	bell.swing_velocity = ( side < 0.f ? 1.f : -1.f ) * swing_angle * 6.2831853f / bell.period;    // 当てた方の向こうへ振れる
	bell.ring_age = 0.f;
	bell.noise_timer = 0.8f;
	bell.cooldown = 0.5f;
	sound_request::play_at( entity, bell.sound.c_str(), center );
	sound_request::play( entity, ( bell.sound + "-low" ).c_str() );    // 低い響きは、どこにいても体に届く
	debug_log( "[追いかけっこ] 鐘が鳴った" );
	return true;
}

} // namespace blue_sky::ecs
