#include "ZiplineSystem.h"

#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/component/chase/RideComponent.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void ZiplineSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;
	auto* ride = player.entity->get_component< RideComponent >();
	if ( ! ride ) { return; }

	const float dt = time_manager_->get_delta_time();
	constexpr float handle_drop = 0.10f;    // 取っ手は、綱の少し下

	for ( std::size_t i = 0; i < game.stage.ziplines.size(); ++i )
	{
		const auto& line = game.stage.ziplines[ i ];
		const Vector from( line.from.x, line.from.y, line.from.z ), to( line.to.x, line.to.y, line.to.z );
		const float length = ( to - from ).length();
		const Vector direction = ( to - from ) * ( 1.f / length );
		Vector handle = from;

		if ( ride->line == i )
		{
			// 坂なりに速くなり、終わりの手前でゆるめる
			const float limit = std::clamp( ( length - ride->along ) * 2.2f, 2.5f, 13.f );
			ride->speed = ( std::min )( ride->speed + 6.5f * dt, limit );
			ride->along = ( std::min )( length, ride->along + ride->speed * dt );
			handle = from + direction * ride->along;

			const bool is_over = ride->along >= length || player.input.jump || ! game.is_playing();
			chase::teleport( player, handle - Vector( 0.f, RideComponent::get_hang( ride->along ), 0.f ) );
			player.fps.fall_speed = 0.f;
			player.posture.prev_position = player.get_position();    // 歩いたことにしない
			player.posture.roof_noise_radius = RideComponent::noise_radius;
			player.posture.noise_sound = "zipline";
			player.posture.noise_cause = "滑車の音を聞かれた";
			sound_request::play( player.entity, "zipline", true, false );
			if ( is_over )
			{
				ride->line.reset();
				sound_request::stop( player.entity, "zipline" );
				sound_request::play( player.entity, "land" );
			}
		}

		if ( auto* transform = i < game.stage.zipline_handles.size() ? chase::find_transform( game, game.stage.zipline_handles[ i ] ) : nullptr ) { transform->transform.set_position( handle - Vector( 0.f, handle_drop, 0.f ) ); }
	}
}

} // namespace blue_sky::ecs
