#include "BellViewSystem.h"

#include <blue_sky/ecs/chase/BellWave.h>
#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

void BellViewSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& player = found->player;

	float shake = 0.f;
	for ( const auto& [ id, tuple ] : get_component_list() )
	{
		const auto& bell = * std::get< BellComponent* >( tuple );
		const float distance = ( std::get< core::ecs::TransformComponent* >( tuple )->transform.get_position() - player.get_eye() ).length();
		shake = ( std::max )( shake, bell_wave::get_shake( bell, distance ) * ( std::min )( 1.f, 0.55f * bell.size ) );    // 大きな鐘ほど、強く
	}
	if ( shake <= 0.f ) { return; }

	const float clock = found->run.clock;
	player.camera.fov *= 1.f - 0.07f * shake;    // 波に押されて、視野が一瞬せまくなる
	player.fps.roll += 0.016f * shake * ( std::sin( clock * 41.f ) + 0.5f * std::sin( clock * 67.f + 1.f ) );
}

} // namespace blue_sky::ecs
