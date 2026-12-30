#include "SoundMuffleSystem.h"

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>
#include <core/sound/Sound.h>
#include <core/sound/SoundManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void SoundMuffleSystem::update()
{
	const auto game = chase::find_game( * get_entity_manager() );
	if ( ! game ) { return; }
	const float dt = time_manager_->get_delta_time();

	for ( const auto& [ id, components ] : get_component_list() )
	{
		auto& sound = * std::get< SoundComponent* >( components );

		// これから鳴る音・動く音の位置を写す。位置の無い頼みは、物体の所で鳴る
		for ( const auto& request : sound.requests )
		{
			if ( request.action != SoundComponent::Action::PLAY && request.action != SoundComponent::Action::MOVE ) { continue; }

			const auto* transform = request.position ? nullptr : get_entity_manager()->find( id )->get_component< core::ecs::TransformComponent >();
			if ( ! request.position && ! transform ) { continue; }
			const Vector position = request.position ? * request.position : transform->transform.get_position();

			auto found = std::find_if( sound.muffles.begin(), sound.muffles.end(), [&] ( const auto& m ) { return m.name == request.name; } );
			const bool is_new = found == sound.muffles.end();
			if ( is_new ) { found = sound.muffles.insert( found, { request.name } ); }
			const bool is_moved = ( position - found->position ).length() > 2.f;    // 同じ音が、離れた所で鳴り直した
			found->position = position;
			if ( is_new || is_moved ) { found->amount = found->goal = get_blocked_rate( * game, position, found->name ); found->check_timer = 0.1f; }
		}

		for ( auto& muffle : sound.muffles )
		{
			muffle.check_timer -= dt;
			if ( muffle.check_timer <= 0.f )
			{
				muffle.check_timer = 0.1f;
				muffle.goal = get_blocked_rate( * game, muffle.position, muffle.name );
			}
			muffle.amount += ( muffle.goal - muffle.amount ) * ( 1.f - std::exp( -dt / 0.12f ) );    // 角を曲がると、なめらかに開ける
		}
	}
}

float SoundMuffleSystem::get_blocked_rate( const chase::Game& game, const Vector& position, const string_t& name ) const
{
	const Vector ear = game.player.get_eye();
	const float distance = ( position - ear ).length();
	const auto* sound = sound_manager_ ? sound_manager_->get_sound( name.c_str() ) : nullptr;
	if ( distance < 2.f || distance > ( sound ? sound->get_distance_model() : core::sound::DistanceModel() ).silent ) { return 0.f; }    // 自分の音と、遠すぎて鳴らない音は、調べない

	auto is_blocked = [&] ( const Vector& from, const Vector& to ) { return physics_manager_->ray_test_closest( from, to, & game.player.body.handle ).hit; };
	auto to_source = [&] ( float height )    // 床や、音を出した物そのものには当てない
	{
		const Vector to = position + Vector( 0.f, height, 0.f ) - ear;
		return ear + to * ( 1.f - 0.4f / ( std::max )( 0.8f, to.length() ) );
	};

	const float direct = ( is_blocked( ear, to_source( 0.3f ) ) ? 0.5f : 0.f ) + ( is_blocked( ear, to_source( 0.9f ) ) ? 0.5f : 0.f );
	if ( direct <= 0.f ) { return 0.f; }

	// 上を回って届くなら（木箱や低い塀の陰）、少しだけ
	const Vector source = to_source( 0.9f );
	const Vector over( ( ear.x() + source.x() ) * 0.5f, ( std::max )( ear.y(), source.y() ) + 1.5f, ( ear.z() + source.z() ) * 0.5f );
	return is_blocked( ear, over ) || is_blocked( over, source ) ? direct : direct * 0.35f;
}

} // namespace blue_sky::ecs
