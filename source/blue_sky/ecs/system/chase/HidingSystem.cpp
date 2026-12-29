#include "HidingSystem.h"

#include <Scene/ChaseStageLayout.h>
#include <blue_sky/DebugLog.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>

#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void HidingSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& stage = game.stage;
	auto& run = game.run;
	auto& player = game.player;
	auto& enemies = game.enemies;

	auto* perceivable = & player.perceivable;
	perceivable->is_hidden = false;
	if ( player.hiding.phase == HidingComponent::Phase::None ) { return; }

	const auto& h = stage.hideouts[ player.hiding.hideout ];
	const Vector inside( h.inside.x, h.inside.y, h.inside.z );
	const Vector exit( h.exit.x, h.exit.y, h.exit.z );
	perceivable->emitting_noise = false;

	if ( player.hiding.phase == HidingComponent::Phase::Entering )
	{
		// 段ボールのほかは、入り終わるまで外に立っている
		chase::teleport( player, h.is_soft ? inside : exit );
		for ( const auto& enemy : enemies )
		{
			// あやしんで見つめている間に隠れれば、間に合う
			player.hiding.is_seen = player.hiding.is_seen || ( enemy.pursuit.has_just_seen( 0.1f ) && enemy.alert.state >= ai::AlertState::Searching );
		}
		player.hiding.timer -= time_manager_->get_delta_time();
		if ( player.hiding.timer > 0.f ) { return; }

		player.hiding.phase = HidingComponent::Phase::Inside;
		player.fps.yaw = std::atan2( exit.x() - ( h.rect.min_x + h.rect.max_x ) * 0.5f, exit.z() - ( h.rect.min_z + h.rect.max_z ) * 0.5f );    // 外を向く
		debug_log( string_t( "[追いかけっこ] " ) + h.name + "に隠れた" + ( player.hiding.is_seen ? "（見られていた）" : "" ) );
	}

	if ( player.hiding.phase == HidingComponent::Phase::Leaving )
	{
		player.hiding.timer -= time_manager_->get_delta_time();
		chase::teleport( player, exit );
		if ( player.hiding.timer <= 0.f ) { player.hiding.phase = HidingComponent::Phase::None; }
		return;
	}

	chase::teleport( player, inside );
	perceivable->is_hidden = true;
	if ( ! player.hiding.is_seen ) { return; }

	// 入る所を見られていた : 路地の敵がまっすぐ来て、引き出す（屋根の見張りと門番は、知らせるだけで離れない）
	for ( auto& enemy : enemies )
	{
		auto* perception = & enemy.perception;
		if ( enemy.sentry || perception->downed ) { continue; }

		perception->last_seen_position = exit;
		perception->has_last_seen = true;
		enemy.alert.awareness = 1.f;

		const Vector to_enemy = enemy.transform.transform.get_position() - exit;
		if ( std::hypot( to_enemy.x(), to_enemy.z() ) < 1.2f )
		{
			run.attacker = enemy.index;
			chase::record_notice( game, & enemy, "" );
			run.alarm_cause = "隠れる所を見られていた";
			chase::fail_run( game );
			return;
		}
	}
}

} // namespace blue_sky::ecs
