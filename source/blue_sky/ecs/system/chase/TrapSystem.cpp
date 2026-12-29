#include "TrapSystem.h"

#include <core/ecs/EntityManager.h>

namespace blue_sky::ecs
{

using core::math::Vector;

void TrapSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& stage = game.stage;
	auto& run = game.run;
	auto& player = game.player;

	const Vector ppos = player.get_position();

	// 仕掛け : 触れると警報
	if ( game.is_playing() && ! run.is_alarm_raised )
	{
		for ( const auto& trap : stage.traps )
		{
			if ( ppos.y() < trap.top && ppos.y() > trap.bottom && trap.rect.contains( ppos.x(), ppos.z() ) )
			{
				chase::raise_alarm( game, trap.cause, ppos );
				chase::record_notice( game, nullptr, "alarm" );
				break;
			}
		}
	}

	// 鳴った後は切れて、見えなくなる（気づかれた瞬間を見せ直す間は、また見せる）
	for ( std::size_t i = 0; i < stage.trap_marks.size(); ++i )
	{
		if ( auto* mark = chase::find_transform( game, stage.trap_marks[ i ] ) ) { mark->transform.set_position( stage.trap_mark_positions[ i ] + Vector( 0.f, run.is_alarm_raised && ! run.is_replaying ? -1000.f : 0.f, 0.f ) ); }
	}
}

} // namespace blue_sky::ecs
