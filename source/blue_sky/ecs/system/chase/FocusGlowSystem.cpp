#include "FocusGlowSystem.h"

#include <blue_sky/ecs/chase/FocusObjects.h>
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
		const float glow = part.object < player.focus.glow.size() ? player.focus.glow[ part.object ] : 0.f;    // FocusObjects::none() の物は、見ても光らない（ゆっくりした明滅だけ）
		if ( auto* shader = graphics_manager_->resolve_shader( part.shader ) ) { shader->set_color( "color", get_glow_color( part.color, ( std::max )( glow, part.idle * ( 0.5f + 0.5f * std::sin( player.focus.glow_clock * 2.2f ) ) ), player.focus.glow_clock ) ); }
	} );
}

std::size_t FocusGlowSystem::get_focused_object( const chase::Game& game ) const
{
	auto& player = game.player;
	const auto& stage = game.stage;
	const chase::FocusObjects objects = { game.enemies.size(), stage.hideouts.size(), stage.cans.size(), stage.pickups.size(), stage.ziplines.size() };

	switch ( player.focus.kind )
	{
	case FocusComponent::Kind::Item:        return objects.item();
	case FocusComponent::Kind::EnemyBack:
	case FocusComponent::Kind::DownedEnemy: return objects.enemy( player.focus.enemy );
	case FocusComponent::Kind::Stash:
	case FocusComponent::Kind::Hideout:     return objects.hideout( player.focus.hideout );
	case FocusComponent::Kind::Can:         return objects.can( player.focus.can );
	case FocusComponent::Kind::Pickup:       return objects.pickup( player.focus.pickup );
	case FocusComponent::Kind::Zipline:     return objects.zipline( player.focus.zipline );
	default:                      return objects.none();
	}
}

core::Color FocusGlowSystem::get_glow_color( const core::Color& base, float glow, float clock ) const
{
	// 元の色と模様を残したまま、温かい光が当たったように明るくする（1 を超えてよい）
	const float t = glow * ( 0.30f + 0.06f * std::sin( clock * 3.f ) );
	return core::Color( base.r() * ( 1.f + t ) + t * 0.5f, base.g() * ( 1.f + t ) + t * 0.44f, base.b() * ( 1.f + t ) + t * 0.32f, 1.f );
}

} // namespace blue_sky::ecs
