#include "FocusSystem.h"

#include <blue_sky/ecs/component/chase/ClimbComponent.h>
#include <blue_sky/ecs/component/chase/RideComponent.h>

#include <blue_sky/ecs/component/chase/ToolPickupComponent.h>

#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void FocusSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& stage = game.stage;
	auto& run = game.run;
	auto& player = game.player;
	auto& enemies = game.enemies;

	player.focus.kind = FocusComponent::Kind::None;
	if ( run.end != ChaseRunComponent::End::None ) { return; }
	if ( const auto* ride = player.entity->get_component< RideComponent >(); ride && ride->line ) { return; }
	if ( const auto* climb = player.entity->get_component< ClimbComponent >(); climb && climb->is_climbing ) { return; }
	if ( player.hiding.phase == HidingComponent::Phase::Inside ) { player.focus.kind = FocusComponent::Kind::Leave; return; }
	if ( player.hiding.phase != HidingComponent::Phase::None )   { return; }

	const Vector ppos = player.get_position();
	const Vector eye  = player.get_eye();
	const Vector look( std::sin( player.fps.yaw ) * std::cos( player.fps.pitch ), -std::sin( player.fps.pitch ), std::cos( player.fps.yaw ) * std::cos( player.fps.pitch ) );

	// 手の届く物のうち、視線に一番近い物
	float best = 0.6f;
	auto consider = [&] ( FocusComponent::Kind focus, const Vector& target )
	{
		const Vector to = target - eye;
		const float length = to.length();
		const float along = length < 0.3f ? 1.f : look.dot( to ) / length;
		if ( along <= best ) { return false; }

		best = along;
		player.focus.kind = focus;
		return true;
	};

	const bool is_carrying = player.tool.carried.has_value();
	if ( ! is_carrying && ! run.has_item && ( stage.item_position - eye ).length() < 2.2f ) { consider( FocusComponent::Kind::Item, stage.item_position ); }

	for ( std::size_t i = 0; i < stage.hideouts.size(); ++i )
	{
		const auto& h = stage.hideouts[ i ];
		if ( std::abs( ppos.y() - h.floor ) > 1.f || ! chase::has_room( game, i ) ) { continue; }
		const float dx = ppos.x() - std::clamp( ppos.x(), h.rect.min_x, h.rect.max_x );
		const float dz = ppos.z() - std::clamp( ppos.z(), h.rect.min_z, h.rect.max_z );
		if ( std::hypot( dx, dz ) > 1.4f ) { continue; }

		// 大きい物はどこを見ていてもよいように、目に一番近い所と真ん中の間を狙いとする
		const Vector target( ( h.rect.min_x + h.rect.max_x ) * 0.25f + ( ppos.x() - dx ) * 0.5f, h.floor + 0.9f, ( h.rect.min_z + h.rect.max_z ) * 0.25f + ( ppos.z() - dz ) * 0.5f );
		if ( consider( is_carrying ? FocusComponent::Kind::Stash : FocusComponent::Kind::Hideout, target ) ) { player.focus.hideout = i; }
	}

	// 倒れた敵を運んでいる間は、隠れ場所に押し込むか、その場に下ろすか
	if ( is_carrying )
	{
		if ( player.focus.kind == FocusComponent::Kind::None ) { player.focus.kind = FocusComponent::Kind::Drop; }
		return;
	}

	// 空き缶 : 持てるのは 1 個
	for ( std::size_t i = 0; i < stage.cans.size() && ! player.tool.held_can; ++i )
	{
		const auto* can = chase::find_transform( game, stage.cans[ i ] );
		if ( ! can ) { continue; }
		const Vector p = can->transform.get_position();
		if ( ( p - eye ).length() < 2.3f && consider( FocusComponent::Kind::Can, p ) ) { player.focus.can = i; }
	}

	// 落ちている道具（石・花火・煙玉・傘）。もう持てない物には働きかけられない
	for ( std::size_t i = 0; i < stage.pickups.size(); ++i )
	{
		auto* entity = game.entity_manager.find( stage.pickups[ i ] );
		const auto* pickup = entity ? entity->get_component< ToolPickupComponent >() : nullptr;
		const int* count = pickup ? player.tool.find_count( pickup->item ) : nullptr;
		if ( ! count || pickup->is_taken || * count >= ToolComponent::get_max( pickup->item ) ) { continue; }
		const Vector p = entity->get_component< core::ecs::TransformComponent >()->transform.get_position();
		if ( ( p - eye ).length() < 2.3f && consider( FocusComponent::Kind::Pickup, p ) ) { player.focus.pickup = i; }
	}

	// 滑車の取っ手
	for ( std::size_t i = 0; i < stage.ziplines.size(); ++i )
	{
		const Vector p( stage.ziplines[ i ].from.x, stage.ziplines[ i ].from.y, stage.ziplines[ i ].from.z );
		if ( std::hypot( p.x() - ppos.x(), p.z() - ppos.z() ) > RideComponent::reach || std::abs( p.y() - RideComponent::hang - RideComponent::hop - ppos.y() ) > 0.5f ) { continue; }
		if ( consider( FocusComponent::Kind::Zipline, ( p + Vector( stage.ziplines[ i ].to.x, stage.ziplines[ i ].to.y, stage.ziplines[ i ].to.z ) ) * 0.5f ) || consider( FocusComponent::Kind::Zipline, p ) ) { player.focus.zipline = i; }    // 滑る先を見ていても、取っ手を見ていてもよい
	}

	// 敵 : 倒れていれば運ぶ（屋根の見張りは運べない）。背後からなら倒す（条件は InteractSystem と同じ）
	for ( auto& enemy : enemies )
	{
		const auto& transform = enemy.transform.transform;
		const Vector epos = transform.get_position();
		Vector to_player = ppos - epos;
		to_player.set_y( 0.f );
		const float distance = to_player.length();
		if ( std::abs( ppos.y() - epos.y() ) > 1.5f ) { continue; }

		if ( enemy.perception.downed )
		{
			if ( ! enemy.is_lookout() && ! enemy.pursuit.stashed && distance < 2.f && consider( FocusComponent::Kind::DownedEnemy, epos + Vector( 0.f, 0.8f, 0.f ) ) ) { player.focus.enemy = enemy.index; }
		}
		else if ( distance > 0.01f && distance <= 2.5f && transform.forward().dot( to_player ) / distance <= -0.2f )
		{
			if ( consider( FocusComponent::Kind::EnemyBack, epos + Vector( 0.f, 1.2f, 0.f ) ) ) { player.focus.enemy = enemy.index; }
		}
	}
}

} // namespace blue_sky::ecs
