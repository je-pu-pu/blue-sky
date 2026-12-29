#include "EscapeSystem.h"

#include <Scene/ChaseStageLayout.h>
#include <blue_sky/DebugLog.h>
#include <blue_sky/ecs/SoundRequest.h>

#include <core/ecs/EntityManager.h>

#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void EscapeSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& run = game.run;
	auto& player = game.player;

	const Vector ppos = player.get_position();

	if ( run.has_item && ( std::abs( ppos.x() ) > chase_stage::escape_half || std::abs( ppos.z() ) > chase_stage::escape_half ) )
	{
		sound_request::play( player.entity, "clear" );
		run.is_quiet_escape = ! run.is_alarm_raised;
		debug_log( string_t( "[追いかけっこ] 逃げ切った（" ) + ( ppos.z() > chase_stage::escape_half ? "北" : ppos.x() > 0.f ? "東" : "西" ) + "の門" + ( run.is_quiet_escape ? "・気づかれずに" : "" ) + "）" );
		chase::begin_run_end( game, ChaseRunComponent::End::Escaped );
	}
}

} // namespace blue_sky::ecs
