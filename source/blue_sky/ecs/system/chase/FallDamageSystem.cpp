#include "FallDamageSystem.h"

#include <blue_sky/chase/ChaseStageLayout.h>
#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>

namespace blue_sky::ecs
{

using core::math::Vector;

void FallDamageSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& stage = game.stage;
	auto& player = game.player;

	if ( player.health.fall_flash > 0.f )
	{
		player.health.fall_flash -= time_manager_->get_delta_time();
	}

	constexpr float safe_speed   = 8.f;     // この着地速度までは無傷 (m/s。約 3.3m 落ちたとき)
	constexpr float lethal_speed = 17.f;    // この着地速度で、満タンから倒れる (m/s。約 14.7m)。2 階ぶん（6.4m）で走れないけが、3・4 階ぶん（9.6・12.8m）で深手、5 階ぶん（16m）で倒れる
	const float impact = player.fps.landing_impact;

	// 段ボールの束に落ちたら、けがをせず、そのまま隠れる
	if ( impact > 3.f && player.hiding.phase == HidingComponent::Phase::None )
	{
		const Vector ppos = player.get_position();
		for ( std::size_t i = 0; i < stage.hideouts.size(); ++i )
		{
			if ( stage.hideouts[ i ].is_soft && std::abs( ppos.y() - stage.hideouts[ i ].floor ) < 1.f && stage.hideouts[ i ].rect.contains( ppos.x(), ppos.z(), 0.2f ) )
			{
				chase::begin_hiding( game, i );
				return;
			}
		}
	}

	// 着地音: 実際に落ちてからの着地だけ（階段の小さな段差では鳴らさないよう閾値）。
	if ( impact > 3.f )
	{
		sound_request::play( player.entity, "land" );
	}

	// 傘を開いていれば終端速度（3m/s）で着地するので、必ず無傷側に入る。
	if ( impact <= safe_speed )
	{
		return;
	}

	// 無傷速度〜致死速度を線形補間して HP を削る（致死速度なら満タンからでも死ぬ）。
	const float t = ( impact - safe_speed ) / ( std::max )( 0.01f, lethal_speed - safe_speed );
	player.health.hp  = ( std::max )( 0.f, player.health.hp - player.health.max * ( std::min )( t, 1.f ) );
	player.health.fall_flash = 0.5f;
	player.health.hurt_timer = HealthComponent::hurt_time;    // 撃たれたときと同じ : しばらく治りはじめず、治るまで走れない
	sound_request::play( player.entity, "hit" );   // 落下ダメージ

	if ( player.health.hp <= 0.f )
	{
		chase::fail_run( game );   // 倒れる音も鳴る
	}
}

} // namespace blue_sky::ecs
