#include "EnemyVoiceSystem.h"

#include <blue_sky/DebugLog.h>
#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <utility>

namespace blue_sky::ecs
{

using core::math::Vector;

void EnemyVoiceSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& run = game.run;
	auto& enemies = game.enemies;

	if ( run.quiet_timer > 0.f ) { run.quiet_timer -= time_manager_->get_delta_time(); }

	for ( auto& enemy : enemies ) { update_enemy( game, enemy ); }
}

void EnemyVoiceSystem::update_enemy( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& run = game.run;
	auto& enemies = game.enemies;

	const Vector chest = enemy.footing.position + Vector( 0.f, 1.f, 0.f );

	// 状態が変わったとき
	const int alarmed = static_cast< int >( ai::AlertState::Alarmed );
	const int state   = static_cast< int >( enemy.alert.state );

	// 自分の目や耳で気づいた瞬間を覚える。仲間の声や警報で駆けつけたロボットは、その後、自分で見つけたとき
	{
		constexpr float forget_time = 3.f;    // これより短く見失っただけなら、初めに見つけた瞬間のまま
		const bool is_sensing = state == alarmed && enemy.pursuit.has_sensed && enemy.pursuit.since_detected < 0.1f;
		if ( is_sensing && enemy.pursuit.unsensed_time > forget_time ) { chase::record_notice( game, & enemy, enemy.pursuit.cause_sound ); }
		enemy.pursuit.unsensed_time = is_sensing ? 0.f : enemy.pursuit.unsensed_time + time_manager_->get_delta_time();
	}

	const string_t chasing_name = enemy.voice.get_sound_name( "chasing" );
	const bool has_chasing = ! enemy.sentry;    // 追っている間、体から鳴り続ける音

	const bool has_found_body = std::exchange( enemy.pursuit.has_found_body, false );
	if ( has_found_body && state < alarmed && ! enemy.perception.downed )
	{
		chase::say( game, enemy, "fallen" );    // 倒れている仲間に気づいた : 「おい！ 仲間がやられた！」
		run.quiet_timer = 2.4f;    // 長い言葉なので、ほかのロボットは言い終わるまで待つ
	}
	else if ( enemy.pursuit.prev_state == 0 && state > 0 && state < alarmed )
	{
		chase::say( game, enemy, "what" );
	}
	if ( enemy.pursuit.prev_state != alarmed && state == alarmed )
	{
		if ( has_chasing ) { sound_request::play_at( enemy.entity, chasing_name.c_str(), chest, true ); }
		enemy.pursuit.was_chasing = true;
		enemy.gun.react_timer = 0.6f;

		// 「見つけた！」の声で、もう 1 体にも場所が伝わる
		if ( enemy.pursuit.since_detected < 0.5f )
		{
			for ( auto& other : enemies )
			{
				if ( & other == & enemy || other.perception.downed || other.is_gatekeeper() || other.pursuit.since_detected < 0.5f || ! game.stage.is_alarm_heard( enemy.footing.position, other.footing.position ) ) { continue; }
				other.perception.last_seen_position = other.pursuit.known_position = enemy.pursuit.known_position;
				other.perception.has_last_seen = true;
				other.pursuit.since_detected = 0.f;
				other.pursuit.has_sensed = false;    // 聞いただけ
				other.alert.awareness = ( std::max )( other.alert.awareness, 0.65f );
			}
		}
		if ( enemy.pursuit.has_sensed && enemy.pursuit.since_detected < 0.5f )
		{
			// 探している途中でまた見つけたなら、追っている続きなので「待て」
			chase::say( game, enemy, enemy.pursuit.has_called_out ? "wait" : "found" );
			enemy.pursuit.has_called_out = true;
		}
		else if ( enemy.pursuit.empty_time > 0.f )    { chase::say( game, enemy, "stolen" ); }
		else if ( run.quiet_timer <= 0.f )   { chase::say( game, enemy, "what" ); }    // もう 1 体の声や警報で気づいた。同時にはしゃべらない

		// 花火などに気づいただけ・仲間に知らされただけなら、警報は鳴らさない
		if ( enemy.pursuit.has_sensed && enemy.pursuit.since_detected < 0.5f )
		{
			run.alarm_cause = enemy.pursuit.cause;
			if ( run.is_alarm_raised ) { debug_log( "[追いかけっこ] また見つかった : " + enemy.pursuit.cause ); }
			chase::raise_alarm( game, enemy.pursuit.cause, enemy.pursuit.known_position );
		}
	}
	if ( enemy.pursuit.prev_state > 0 && state == 0 && ! enemy.perception.downed )
	{
		chase::say( game, enemy, enemy.pursuit.was_chasing ? "giveup" : enemy.pursuit.is_wary() ? "where" : "mistake" );    // 追った後なら「いない…戻ろう」、倒れた仲間を見た後なら「どこだ」、あやしんだだけなら「気のせいか」
		enemy.pursuit.was_chasing = enemy.pursuit.has_called_out = false;
		debug_log( "[追いかけっこ] 敵があきらめて、巡回に戻った" + string_t( enemy.is_lookout() ? "（見張り）" : "" ) );
	}
	if ( enemy.pursuit.prev_state == alarmed && state != alarmed )
	{
		if ( has_chasing ) { sound_request::stop( enemy.entity, chasing_name.c_str() ); }
	}

	// 「見失った」は、最後に見た所に着いて、まわりを探してもいないときに 1 回だけ。仲間がまだ追っているなら言わない
	if ( state == static_cast< int >( ai::AlertState::Searching ) && enemy.pursuit.has_called_out && ! enemy.perception.downed && enemy.pursuit.search_time > PursuitComponent::lost_time && run.quiet_timer <= 0.f )
	{
		const bool is_seen_by_others = std::any_of( enemies.begin(), enemies.end(), [&] ( const chase::Enemy& other ) { return & other != & enemy && ! other.perception.downed && other.pursuit.has_sensed && other.pursuit.since_detected < PursuitComponent::chase_memory; } );
		if ( ! is_seen_by_others )
		{
			enemy.pursuit.has_called_out = false;
			debug_log( "[追いかけっこ] 敵が見失った" + string_t( enemy.is_lookout() ? "（見張り）" : "" ) );
			chase::say( game, enemy, "lost" );
		}
	}
	enemy.pursuit.prev_state = state;
	talk( game, enemy );
}

void EnemyVoiceSystem::talk( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& run = game.run;

	const auto  state = enemy.alert.state;

	// 歩きながら話すので、声の位置も敵についていく
	if ( ! enemy.voice.line.empty() )
	{
		sound_request::move( enemy.entity, enemy.voice.get_sound_name( enemy.voice.line ).c_str(), enemy.transform.transform.get_position() + Vector( 0.f, 1.4f, 0.f ) );
	}

	if ( enemy.perception.downed ) { enemy.voice.talk_timer = 3.f; return; }

	// 間は、落ち着いているほど長い。もう 1 体がしゃべっている間は待つ
	const float interval = state == ai::AlertState::Alarmed ? 3.6f : state == ai::AlertState::Searching ? 4.2f : state == ai::AlertState::Suspicious || enemy.pursuit.is_wary() ? 6.f : 15.f;
	enemy.voice.talk_timer -= time_manager_->get_delta_time() / interval;
	if ( enemy.voice.talk_timer > 0.f || run.quiet_timer > 0.f || enemy.gun.is_aiming ) { return; }

	const bool is_second = ++enemy.voice.talk_count % 2 == 0;
	switch ( state )
	{
	case ai::AlertState::Alarmed:    chase::say( game, enemy, is_second ? "escape" : "wait" ); break;
	case ai::AlertState::Searching:  chase::say( game, enemy, is_second ? "comeout" : "where" ); break;
	case ai::AlertState::Suspicious: chase::say( game, enemy, "what" ); break;
	default:                         chase::say( game, enemy, enemy.pursuit.is_wary() ? ( is_second ? "comeout" : "where" ) : is_second ? "calm-2" : "calm-1" ); break;
	}
}

} // namespace blue_sky::ecs
