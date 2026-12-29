#include "ContactEventList.h"

#include <blue_sky/ecs/CollisionQuery.h>

#include <utility>

namespace blue_sky::ecs
{

ContactEventList::Event ContactEventList::classify( const Contact& contact ) const
{
	auto is_active = [ this ] ( core::ecs::EntityId id )
	{
		const CollisionTraitsComponent* traits = collision::find_traits( entity_manager_, id );
		return traits && ! traits->is_dead;
	};

	if ( ! contact.a && ! contact.b )
	{
		return { };
	}

	// 片方が地面（以前は userPointer が nullptr の側）
	if ( ! contact.a || ! contact.b )
	{
		const core::ecs::EntityId id = contact.a ? * contact.a : * contact.b;

		if ( ! is_active( id ) )
		{
			return { };
		}

		return { EventType::GROUND, id, id };
	}

	if ( ! is_active( * contact.a ) || ! is_active( * contact.b ) )
	{
		return { };
	}

	return { EventType::PAIR, * contact.a, * contact.b };
}

void ContactEventList::dispatch( CollisionEventHandler& handler )
{
	// 渡した先で当たりが加わっても壊れないように、一覧を受け取ってから回す
	std::vector< Contact > contacts;
	contacts.swap( contact_list_ );

	for ( const auto& contact : contacts )
	{
		const Event event = classify( contact );

		switch ( event.type )
		{
		case EventType::GROUND:
			handler.on_collide_with_ground( event.a );
			break;

		case EventType::PAIR:
			handler.on_collide( event.a, event.b );
			break;

		default:
			break;
		}
	}

	// 一覧の確保を使い回す（渡した先で加わった組があれば残す）
	contacts.clear();

	if ( contact_list_.empty() )
	{
		contact_list_.swap( contacts );
	}
}

} // namespace blue_sky::ecs
