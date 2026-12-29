#include "BellSystem.h"

#include <blue_sky/DebugLog.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/chase/Throwing.h>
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

		// 飛んでいる物は、このフレームに動いた後の所にある
		manager->for_each< ThrownItemComponent, core::ecs::TransformComponent >( [&] ( core::ecs::EntityId, ThrownItemComponent& item, core::ecs::TransformComponent& t )
		{
			const Vector to = t.transform.get_position();
			if ( item.phase == ThrownItemComponent::Phase::Flying && strike( bell, entity, center, to - item.velocity * dt, to ) ) { item.velocity = item.velocity * -0.25f; ++item.bounces; }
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
		bell.swing_velocity += ( - 26.f * bell.swing - 0.9f * bell.swing_velocity ) * dt;
		bell.swing += bell.swing_velocity * dt;
		core::math::Quaternion q;
		q.set_yaw_pitch_roll( bell.yaw, bell.swing, 0.f );
		transform.transform.set_rotation( q );
	}
}

bool BellSystem::strike( BellComponent& bell, core::ecs::Entity* entity, const Vector& center, const Vector& from, const Vector& to ) const
{
	if ( bell.cooldown > 0.f || throwing::get_distance( from, to, center ) > BellComponent::radius * bell.size ) { return false; }

	const Vector direction = to - from;
	bell.yaw = std::atan2( direction.x(), direction.z() );
	bell.swing_velocity = -2.6f;
	bell.noise_timer = 0.8f;
	bell.cooldown = 0.5f;
	sound_request::play_at( entity, "bell", center );
	debug_log( "[追いかけっこ] 鐘が鳴った" );
	return true;
}

} // namespace blue_sky::ecs
