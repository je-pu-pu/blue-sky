#include "DebrisSystem.h"

#include <core/TimeManager.h>
#include <core/math/Quaternion.h>
#include <core/physics/PhysicsManager.h>

namespace blue_sky::ecs
{

using core::math::Vector;

void DebrisSystem::update()
{
	const float dt = time_manager_->get_delta_time();

	for ( auto& [ id, tuple ] : get_component_list() )
	{
		auto& debris = * std::get< DebrisComponent* >( tuple );
		if ( ! debris.is_moving ) { continue; }
		auto& transform = std::get< core::ecs::TransformComponent* >( tuple )->transform;

		debris.velocity.set_y( debris.velocity.y() - 9.8f * dt );
		debris.angle += debris.spin * dt;

		const Vector from = transform.get_position();
		const Vector to = from + debris.velocity * dt;
		if ( const auto hit = physics_manager_->ray_test_closest( from, to ); hit.hit )
		{
			transform.set_position( hit.point + hit.normal * 0.012f );
			debris.velocity = Vector( 0.f, debris.velocity.y() < 0.f && hit.normal.y() < 0.5f ? debris.velocity.y() : 0.f, 0.f );    // 壁に当たったら、そのまま下へ落ちる
			if ( hit.normal.y() > 0.5f ) { debris.is_moving = false; debris.angle = 0.f; }    // 床では平らに寝る
		}
		else { transform.set_position( to ); }

		core::math::Quaternion q;
		q.set_yaw_pitch_roll( debris.yaw, debris.angle, 0.f );
		transform.set_rotation( q );
	}
}

} // namespace blue_sky::ecs
