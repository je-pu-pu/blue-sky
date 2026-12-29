#include "ToolSystem.h"

#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>

namespace blue_sky::ecs
{

void ToolSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;

	select( game );
	update_umbrella( game );
	auto& spread = game.player.tool.umbrella_spread;
	spread = std::clamp( spread + time_manager_->get_delta_time() * ( game.player.fps.umbrella_open ? 1.f / 0.14f : -1.f / 0.18f ), 0.f, 1.f );

	if ( player.tool.switch_timer > 0.f ) { player.tool.switch_timer -= time_manager_->get_delta_time(); }
}

void ToolSystem::select( chase::Game& game ) const
{
	auto& player = game.player;

	constexpr int count = static_cast< int >( ChaseItem::Max );
	int index = static_cast< int >( player.tool.selected );
	if ( player.input.wheel != 0 && ! player.tool.is_looking )  { index = ( index + ( player.input.wheel > 0 ? count - 1 : 1 ) ) % count; }
	if ( player.input.number >= 0 ) { index = player.input.number; }

	if ( index != static_cast< int >( player.tool.selected ) )
	{
		player.tool.selected = static_cast< ChaseItem >( index );
		sound_request::play( player.entity, "select" );
		player.tool.switch_timer = 0.15f;
	}
}

void ToolSystem::update_umbrella( chase::Game& game ) const
{
	auto& player = game.player;

	// 着地したら閉じる（次の落下では、また 1 本必要）。is_grounded は 1 フレーム前の値だが、開け閉めの判断には十分
	if ( player.fps.is_grounded )
	{
		player.fps.umbrella_open = false;
		player.tool.can_hold_open = true;
		return;
	}

	if ( player.tool.selected != ChaseItem::Umbrella ) { return; }    // 持ち替えても、開いた傘は着地まで開いている

	// 開いている間に、もう一度押すと閉じる。あとは、ふつうに落ちる
	if ( player.fps.umbrella_open )
	{
		if ( ! player.input.use ) { return; }
		player.fps.umbrella_open = false;
		player.tool.can_hold_open = false;
		sound_request::play( player.entity, "umbrella-close" );
		return;
	}

	// 空中で押すと開き、着地するまで開いている。押したまま縁から踏み出しても開く（閉じた後は、押し直すまで開かない）
	if ( ( player.input.use || ( player.input.use_held && player.tool.can_hold_open ) ) && player.tool.umbrella_count > 0 )
	{
		--player.tool.umbrella_count;
		player.fps.umbrella_open = true;
		sound_request::play( player.entity, "umbrella" );
	}
}

} // namespace blue_sky::ecs
