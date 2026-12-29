#include "StageVisualSystem.h"

#include <Scene/ChaseStageLayout.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>

#include <algorithm>

namespace blue_sky::ecs
{

using core::math::Vector;

void StageVisualSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& stage = game.stage;
	auto& run = game.run;
	auto& player = game.player;

	const float dt = time_manager_->get_delta_time();
	auto* item = chase::find_transform( game, stage.item_id );

	if ( game.is_playing() ) { run.item_spin += dt * 1.5f; }
	core::math::Quaternion q;
	q.set_yaw_pitch_roll( run.item_spin, 0.f, 0.f );
	item->transform.set_rotation( q );

	// 扉 : 上から下りてきて、開くときは上がる（当たりは、決まった瞬間に付く・消える）
	for ( std::size_t i = 0; i < stage.gate_doors.size(); ++i )
	{
		float& shift = run.gate_shift[ i ];
		shift = std::clamp( shift + ( run.gate_closed[ i ] ? dt / 0.35f : - dt / 0.6f ), 0.f, 1.f );
		const float up = shift > 0.f ? ( 1.f - shift * shift ) * chase_stage::outer_height : -1000.f;
		chase::find_transform( game, stage.gate_doors[ i ] )->transform.set_position( stage.gate_door_positions[ i ] + Vector( 0.f, up, 0.f ) );
	}

	// 盗んだ品物 : 手元へ飛んでくる
	if ( run.steal_timer > 0.f )
	{
		constexpr float steal_time = 0.25f;
		run.steal_timer -= dt;
		const float t = 1.f - ( std::max )( 0.f, run.steal_timer ) / steal_time;
		const Vector hand = player.get_eye() - Vector( 0.f, 0.45f, 0.f );
		item->transform.set_position( run.steal_timer > 0.f ? stage.item_position + ( hand - stage.item_position ) * ( t * t ) : Vector( 0.f, -1000.f, 0.f ) );
		item->scale = stage.item_scale * ( 1.f - 0.7f * t );
	}
}

} // namespace blue_sky::ecs
