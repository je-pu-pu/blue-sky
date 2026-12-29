#include "HeldCanSystem.h"

#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>

#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void HeldCanSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->player.tool.held_can ) { return; }
	auto& player = found->player;

	auto* can = chase::find_transform( * found, * player.tool.held_can );
	if ( ! can ) { return; }

	const bool is_shown = player.tool.selected == ChaseItem::Can && player.hiding.phase == HidingComponent::Phase::None && ! player.tool.carried;
	if ( ! is_shown ) { can->transform.set_position( Vector( 0.f, -1000.f, 0.f ) ); return; }

	const float yaw = player.fps.yaw, pitch = player.fps.pitch;
	const Vector forward( std::sin( yaw ) * std::cos( pitch ), - std::sin( pitch ), std::cos( yaw ) * std::cos( pitch ) );
	const Vector right( std::cos( yaw ), 0.f, - std::sin( yaw ) );
	const Vector up( std::sin( yaw ) * std::sin( pitch ), std::cos( pitch ), std::cos( yaw ) * std::sin( pitch ) );

	const float pull = player.tool.charge * ( 2.f - player.tool.charge );
	const float shake = pull > 0.95f ? 0.003f * std::sin( player.focus.glow_clock * 55.f ) : 0.f;    // 目いっぱい引くと、手が震える
	can->transform.set_position( player.get_eye() + forward * ( 0.52f - 0.16f * pull ) + right * ( 0.27f + 0.07f * pull + shake ) + up * ( -0.24f + 0.26f * pull ) );

	core::math::Quaternion q;
	q.set_yaw_pitch_roll( yaw + 0.5f, pitch - 0.9f * pull, 1.1f );
	can->transform.set_rotation( q );
}

} // namespace blue_sky::ecs
