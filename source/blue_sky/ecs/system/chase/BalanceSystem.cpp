#include "BalanceSystem.h"

#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>
#include <random>

namespace blue_sky::ecs
{

using core::math::Vector;

void BalanceSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;
	auto* balance = player.entity->get_component< BalanceComponent >();
	if ( ! balance ) { return; }

	const float dt = time_manager_->get_delta_time();
	const Vector ppos = player.get_position();
	player.fps.push = Vector( 0.f, 0.f, 0.f );

	const chase_stage::Beam* beam = nullptr;
	std::size_t index = 0;
	for ( std::size_t i = 0; i < game.stage.beams.size() && game.is_playing(); ++i )
	{
		const auto& b = game.stage.beams[ i ];
		if ( b.rect.contains( ppos.x(), ppos.z(), 0.2f ) && std::abs( ppos.y() - b.top ) < 0.4f ) { beam = & b; index = i; }
	}

	balance->is_on_beam = beam != nullptr;
	balance->amount = std::clamp( balance->amount + ( beam ? dt / 0.6f : - dt / 0.3f ), 0.f, 1.f );
	balance->time += dt;

	// 渡り道のしなり : 乗っている物だけが、ゆっくり上下する（当たりは動かない）
	for ( std::size_t i = 0; i < game.stage.beam_ids.size(); ++i )
	{
		auto* transform = chase::find_transform( game, game.stage.beam_ids[ i ] );
		if ( ! transform ) { continue; }
		Vector p = transform->transform.get_position();
		p.set_y( game.stage.beams[ i ].top - 0.16f - ( beam && i == index ? 0.025f + 0.022f * std::sin( balance->time * 5.1f ) : 0.f ) * balance->amount );
		transform->transform.set_position( p );
	}

	if ( ! beam )
	{
		balance->gust_time = -1.f;
		balance->gust_timer = 1.6f;    // 乗ってすぐには吹かない
		return;
	}

	const bool is_crouched = player.posture.is_crouched, is_running = player.posture.stamina.is_running && player.posture.is_moving;
	const float steady = is_crouched ? 0.25f : is_running ? 1.6f : 1.f;    // しゃがむと体の揺れも小さく、走ると大きい
	const bool along_x = beam->rect.max_x - beam->rect.min_x > beam->rect.max_z - beam->rect.min_z;
	float roll = ( 0.024f * std::sin( balance->time * 1.7f ) + 0.012f * std::sin( balance->time * 3.1f + 1.f ) ) * steady;

	if ( balance->gust_time < 0.f )
	{
		balance->gust_timer -= dt;
		if ( balance->gust_timer <= 0.f )
		{
			const float side = std::uniform_real_distribution< float >( -1.f, 1.f )( game.run.random ) < 0.f ? -1.f : 1.f;
			balance->wind = along_x ? Vector( 0.f, 0.f, side ) : Vector( side, 0.f, 0.f );
			balance->gust_time = 0.f;
			sound_request::play( player.entity, "gust" );
		}
	}
	else
	{
		balance->gust_time += dt;
		const float t = ( balance->gust_time - BalanceComponent::warn_time ) / BalanceComponent::blow_time;
		const Vector right( std::cos( player.fps.yaw ), 0.f, - std::sin( player.fps.yaw ) );
		const float lean = std::clamp( balance->gust_time / BalanceComponent::warn_time, 0.f, 1.f ) * ( t > 0.f ? 1.f - t : 0.35f );
		roll -= 0.13f * lean * balance->wind.dot( right ) * steady;    // 風下へ傾く

		if ( t > 0.f && t < 1.f )
		{
			// 風 1 回で流される長さ : しゃがむと約 0.11m（縁の手前でぎりぎり残る）・歩くと約 0.7m・走ると約 1.2m（足が浮くので、踏ん張れない）
			player.fps.push = balance->wind * ( std::sin( t * 3.1415927f ) * ( is_crouched ? BalanceComponent::crouch_push : is_running ? BalanceComponent::run_push : BalanceComponent::walk_push ) );
		}
		if ( t >= 1.f )
		{
			balance->gust_time = -1.f;
			balance->gust_timer = std::uniform_real_distribution< float >( 2.2f, 4.f )( game.run.random );
		}
	}

	// しゃがんでいれば、風の合間に、板をつかんで真ん中へ戻る。続けて同じ向きに吹かれても落ちない
	if ( is_crouched && player.fps.push.length() <= 0.f )
	{
		const float off = along_x ? ( beam->rect.min_z + beam->rect.max_z ) * 0.5f - ppos.z() : ( beam->rect.min_x + beam->rect.max_x ) * 0.5f - ppos.x();
		const float back = std::clamp( off * 4.f, -0.12f, 0.12f );
		player.fps.push = along_x ? Vector( 0.f, 0.f, back ) : Vector( back, 0.f, 0.f );
	}

	player.fps.roll += roll * balance->amount;
}

} // namespace blue_sky::ecs
