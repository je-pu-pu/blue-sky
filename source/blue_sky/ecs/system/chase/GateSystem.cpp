#include "GateSystem.h"

#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>

#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void GateSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& run = game.run;
	auto& player = game.player;

	const float dt = time_manager_->get_delta_time();
	if ( game.is_playing() && run.gate_timer > 0.f )
	{
		run.gate_timer -= dt;
		if ( run.gate_timer <= 0.f )
		{
			run.is_gate_request = true;
			run.wants_gate_closed = false;
			sound_request::play( player.entity, "gate-open" );
		}
	}

	if ( run.is_gate_request )
	{
		run.is_gate_request = false;
		move_doors( game );
	}
}

void GateSystem::move_doors( chase::Game& game ) const
{
	auto& stage = game.stage;
	auto& run = game.run;
	auto& player = game.player;

	for ( std::size_t i = 0; i < stage.gate_doors.size(); ++i )
	{
		// ちょうど門をくぐっている所には下ろさない（挟まれて動けなくなるため）
		const Vector to_player = player.get_position() - stage.gate_door_positions[ i ];
		const bool is_passing = std::abs( to_player.x() ) < 1.6f && std::abs( to_player.z() ) < 1.6f && ( std::abs( to_player.x() ) < 0.8f || std::abs( to_player.z() ) < 0.8f );

		run.gate_closed[ i ] = run.wants_gate_closed && ! is_passing;
		const Vector bottom = stage.gate_door_positions[ i ] + Vector( 0.f, run.gate_closed[ i ] ? 0.f : -1000.f, 0.f );
		auto* door = game.entity_manager.find( stage.gate_doors[ i ] );
		door->get_component< core::ecs::TransformComponent >()->transform.set_position( bottom );

		// 剛体がまだ無ければ（シーンの始まり）、PhysicsSystem がこの位置で作る
		if ( auto* rb = door->get_component< core::ecs::RigidBodyComponent >(); rb->handle.is_valid() )
		{
			core::math::Transform body;
			body.set_identity();
			body.set_position( bottom + rb->offset );
			rb->handle.set_world_transform( body );
			rb->handle.set_motion_state_transform( body );
		}
	}
}

} // namespace blue_sky::ecs
