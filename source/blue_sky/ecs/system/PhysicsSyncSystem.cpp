#include "PhysicsSyncSystem.h"

#include <blue_sky/ecs/ObjectBody.h>

namespace blue_sky::ecs
{

void PhysicsSyncSystem::update()
{
	for_each( [] ( ComponentTuple& t )
	{
		const auto* body = std::get< PhysicsBodyComponent* >( t );

		if ( ! body->get() )
		{
			return;
		}

		std::get< core::ecs::TransformComponent* >( t )->transform = object_body::read_transform( * body->get(), body->height_offset );
	} );
}

} // namespace blue_sky::ecs
