#include "FocusGlowSystem.h"

#include <blue_sky/ecs/component/chase/GlowComponent.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

void FocusGlowSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;

	const float dt = time_manager_->get_delta_time();
	const std::size_t focused = get_focused_object( game );
	player.focus.glow_clock += dt;

	for ( std::size_t i = 0; i < player.focus.glow.size(); ++i )
	{
		player.focus.glow[ i ] = std::clamp( player.focus.glow[ i ] + ( i == focused ? dt / 0.15f : - dt / 0.25f ), 0.f, 1.f );
	}

	game.entity_manager.for_each< GlowComponent >( [&] ( core::ecs::EntityId, const GlowComponent& part )
	{
		if ( auto* shader = graphics_manager_->resolve_shader( part.shader ) ) { shader->set_color( "color", get_glow_color( part.color, ( std::max )( player.focus.glow[ part.object ], part.idle * ( 0.5f + 0.5f * std::sin( player.focus.glow_clock * 2.2f ) ) ), player.focus.glow_clock ) ); }
	} );
}

std::size_t FocusGlowSystem::get_focused_object( const chase::Game& game ) const
{
	auto& player = game.player;
	auto& enemies = game.enemies;

	switch ( player.focus.kind )
	{
	case FocusComponent::Kind::Item:        return 0;
	case FocusComponent::Kind::EnemyBack:
	case FocusComponent::Kind::DownedEnemy: return 1 + player.focus.enemy;
	case FocusComponent::Kind::Stash:
	case FocusComponent::Kind::Hideout:     return 1 + enemies.size() + player.focus.hideout;
	case FocusComponent::Kind::Can:         return 1 + enemies.size() + game.stage.hideouts.size() + player.focus.can;
	case FocusComponent::Kind::Pickup:       return 1 + enemies.size() + game.stage.hideouts.size() + game.stage.cans.size() + player.focus.pickup;
	case FocusComponent::Kind::Zipline:     return 1 + enemies.size() + game.stage.hideouts.size() + game.stage.cans.size() + game.stage.pickups.size() + player.focus.zipline;
	default:                      return player.focus.glow.size();
	}
}

core::Color FocusGlowSystem::get_glow_color( const core::Color& base, float glow, float clock ) const
{
	// 元の色と模様を残したまま、温かい光が当たったように明るくする（1 を超えてよい）
	const float t = glow * ( 0.30f + 0.06f * std::sin( clock * 3.f ) );
	return core::Color( base.r() * ( 1.f + t ) + t * 0.5f, base.g() * ( 1.f + t ) + t * 0.44f, base.b() * ( 1.f + t ) + t * 0.32f, 1.f );
}

} // namespace blue_sky::ecs
