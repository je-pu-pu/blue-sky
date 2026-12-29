#include "CoinSystem.h"

#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>

#include <algorithm>
#include <string>

namespace blue_sky::ecs
{

using core::math::Vector;

void CoinSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto* purse = game.player.entity->get_component< CoinPurseComponent >();
	if ( ! purse ) { return; }

	const float dt = time_manager_->get_delta_time();
	purse->streak_timer = ( std::max )( 0.f, purse->streak_timer - dt );
	if ( purse->streak_timer <= 0.f ) { purse->streak = 0; }

	const Vector chest = game.player.get_position() + Vector( 0.f, 0.85f, 0.f );
	const bool can_take = game.is_playing() && game.player.hiding.phase == HidingComponent::Phase::None;

	for ( auto& [ id, tuple ] : get_component_list() )
	{
		auto& coin = * std::get< CoinComponent* >( tuple );
		auto& transform = std::get< core::ecs::TransformComponent* >( tuple )->transform;
		auto& halo = * std::get< HaloComponent* >( tuple );

		if ( coin.is_taken && coin.fly_timer <= 0.f ) { continue; }

		if ( ! coin.is_taken && can_take && ( coin.home - chest ).length() < CoinComponent::reach )
		{
			coin.is_taken = true;
			coin.fly_timer = CoinComponent::fly_time;
			++purse->count;
			++purse->streak;
			purse->streak_timer = CoinPurseComponent::streak_time;
			sound_request::play( game.player.entity, ( "coin-" + std::to_string( ( std::min )( purse->streak, CoinPurseComponent::notes ) ) ).c_str() );
		}

		coin.spin += dt * ( coin.is_taken ? 24.f : 2.4f );
		core::math::Quaternion rotation;
		rotation.set_yaw_pitch_roll( coin.spin, 0.f, 0.f );
		transform.set_rotation( rotation );

		if ( ! coin.is_taken ) { continue; }

		coin.fly_timer -= dt;
		const float t = std::clamp( 1.f - coin.fly_timer / CoinComponent::fly_time, 0.f, 1.f );
		halo.power = coin.glow * ( 1.f - t ) * 2.f;
		transform.set_position( coin.fly_timer > 0.f ? coin.home + ( chest - coin.home ) * ( t * t ) : Vector( 0.f, -1000.f, 0.f ) );
	}
}

} // namespace blue_sky::ecs
