#include "PlayerInventoryObject.h"

#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/component/PickupComponent.h>

#include <core/ecs/EntityManager.h>

namespace blue_sky::ecs
{

PlayerInventoryObject::PlayerInventoryObject( core::ecs::Entity* e )
	: object( e )
	, inventory( e ? e->get_component< PlayerInventoryComponent >() : nullptr )
{

}

void PlayerInventoryObject::play_sound( const char_t* name ) const
{
	sound_request::play( object.get_entity(), name );
}

void PlayerInventoryObject::restart()
{
	if ( ! inventory )
	{
		return;
	}

	inventory->has_medal = false;

	for ( int n = 0; n < static_cast< int >( ItemType::MAX ); n++ )
	{
		inventory->item_count[ n ] = 0;
	}

	inventory->item_count[ static_cast< int >( ItemType::SCOPE ) ] = 1;
	inventory->selected_item_type = ItemType::NONE;
	inventory->stone_list.clear();
}

bool PlayerInventoryObject::pick_stone( const GameObjectRef& stone )
{
	if ( ! inventory )
	{
		return false;
	}

	inventory->item_count[ static_cast< int >( ItemType::STONE ) ]++;
	inventory->selected_item_type = ItemType::STONE;

	inventory->stone_list.push_back( stone );

	play_sound( "stone-get" );

	return true;
}

bool PlayerInventoryObject::pick_up( PickupKind kind )
{
	if ( ! inventory )
	{
		return false;
	}

	switch ( kind )
	{
	case PickupKind::MEDAL:
		inventory->has_medal = true;
		play_sound( "medal-get" );
		break;

	case PickupKind::ROCKET:
		inventory->item_count[ static_cast< int >( ItemType::ROCKET ) ]++;
		inventory->selected_item_type = ItemType::ROCKET;
		play_sound( "rocket-get" );
		break;

	case PickupKind::UMBRELLA:
		// 以前から、傘を拾ってもプレイヤーは何もしない（傘は消える）
		break;

	default:
		break;
	}

	return true;
}

void PlayerInventoryObject::select_prev_item()
{
	if ( ! inventory )
	{
		return;
	}

	for ( int type = static_cast< int >( inventory->selected_item_type ) - 1; type >= static_cast< int >( ItemType::NONE ); type-- )
	{
		if ( type == static_cast< int >( ItemType::NONE ) || inventory->item_count[ type ] )
		{
			inventory->selected_item_type = static_cast< ItemType >( type );
			play_sound( "click" );
			break;
		}
	}
}

void PlayerInventoryObject::select_next_item()
{
	if ( ! inventory )
	{
		return;
	}

	for ( int type = static_cast< int >( inventory->selected_item_type ) + 1; type < static_cast< int >( ItemType::MAX ); type++ )
	{
		if ( inventory->item_count[ type ] )
		{
			inventory->selected_item_type = static_cast< ItemType >( type );
			play_sound( "click" );
			break;
		}
	}
}

bool PlayerInventoryObject::use_rocket()
{
	if ( ! inventory || inventory->get_item_count( ItemType::ROCKET ) <= 0 )
	{
		return false;
	}

	inventory->item_count[ static_cast< int >( ItemType::ROCKET ) ]--;

	if ( inventory->item_count[ static_cast< int >( ItemType::ROCKET ) ] <= 0 )
	{
		inventory->selected_item_type = ItemType::NONE;
	}

	return true;
}

std::optional< GameObjectRef > PlayerInventoryObject::use_stone()
{
	if ( ! inventory || inventory->get_item_count( ItemType::STONE ) <= 0 || inventory->stone_list.empty() )
	{
		return std::nullopt;
	}

	GameObjectRef stone = inventory->stone_list.back();
	inventory->stone_list.pop_back();
	inventory->item_count[ static_cast< int >( ItemType::STONE ) ]--;

	if ( inventory->item_count[ static_cast< int >( ItemType::STONE ) ] <= 0 )
	{
		inventory->selected_item_type = ItemType::NONE;
	}

	return stone;
}

} // namespace blue_sky::ecs
