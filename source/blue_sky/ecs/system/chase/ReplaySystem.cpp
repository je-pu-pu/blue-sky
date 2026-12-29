#include "ReplaySystem.h"

#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>

namespace blue_sky::ecs
{

using core::math::Vector;

void ReplaySystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	const auto& run = game.run;

	core::math::Quaternion q;
	q.set_yaw_pitch_roll( run.notice.yaw, 0.f, 0.f );
	const float squash = run.notice.is_crouched ? 0.55f : 1.f;

	for ( const auto& part : game.stage.figure )
	{
		auto* t = chase::find_transform( game, part.entity_id );
		if ( ! t ) { continue; }
		if ( ! run.is_replaying ) { t->transform.set_position( Vector( 0.f, -1000.f, 0.f ) ); continue; }

		t->transform.set_rotation( q );
		const Vector right = t->transform.right();
		t->transform.set_position( run.notice.place + right * part.offset.x() + Vector( 0.f, part.offset.y() * squash, 0.f ) );
		t->scale = Vector( part.size.x(), part.size.y() * squash, part.size.z() );
	}
}

} // namespace blue_sky::ecs
