#include "ToolSystem.h"

#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>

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

	// 接地したら閉じる（次の落下ではまた 1 個必要）。
	// is_grounded は System が出すので 1 フレーム前の値だが、開閉の判断には十分。
	if ( player.fps.is_grounded )
	{
		player.fps.umbrella_open = false;
		return;
	}

	// 空中で左ボタンを押している間だけ開く。閉→開になる瞬間に 1 個消費する。
	// press で見るのは、地上で構えたまま縁から踏み出す（＝空中に出た瞬間に開く）ため。
	if ( player.input.use_held && player.tool.selected == ChaseItem::Umbrella )
	{
		if ( ! player.fps.umbrella_open && player.tool.umbrella_count > 0 )
		{
			--player.tool.umbrella_count;
			player.fps.umbrella_open = true;
			sound_request::play( player.entity, "umbrella" );   // 傘を開く
		}
	}
	else
	{
		player.fps.umbrella_open = false;
	}
}

} // namespace blue_sky::ecs
