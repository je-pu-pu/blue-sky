#include "HeldItemSystem.h"

#include <blue_sky/ecs/chase/Throwing.h>
#include <blue_sky/ecs/component/chase/HeldItemComponent.h>

#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>

#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void HeldItemSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;
	const auto* held = player.entity->get_component< HeldItemComponent >();

	auto hide = [&] ( core::ecs::EntityId id ) { if ( auto* t = id ? chase::find_transform( game, id ) : nullptr ) { t->transform.set_position( Vector( 0.f, -1000.f, 0.f ) ); } };
	if ( held ) { for ( const auto id : { held->firework, held->smoke, held->slingshot, held->stone, held->bands[ 0 ], held->bands[ 1 ] } ) { hide( id ); } }
	if ( player.tool.held_can ) { hide( * player.tool.held_can ); }

	const ChaseItem item = player.tool.selected;
	const bool is_free = player.hiding.phase == HidingComponent::Phase::None && ! player.tool.carried && ! game.run.is_replaying;
	if ( ! is_free || ! throwing::is_throwable( item ) || ( item != ChaseItem::Slingshot && throwing::get_count( player.tool, item ) <= 0 ) ) { return; }

	const float yaw = player.fps.yaw, pitch = player.fps.pitch;
	const Vector forward( std::sin( yaw ) * std::cos( pitch ), - std::sin( pitch ), std::cos( yaw ) * std::cos( pitch ) );
	const Vector right( std::cos( yaw ), 0.f, - std::sin( yaw ) );
	const Vector up( std::sin( yaw ) * std::sin( pitch ), std::cos( pitch ), std::cos( yaw ) * std::sin( pitch ) );
	const Vector eye = player.get_eye();

	const float pull = player.tool.charge * ( 2.f - player.tool.charge );
	const float shake = pull > 0.95f ? 0.003f * std::sin( player.focus.glow_clock * 55.f ) : 0.f;    // 目いっぱい引くと、震える
	auto place = [&] ( core::ecs::EntityId id, const Vector& position, float roll_pitch, float roll )
	{
		auto* t = id ? chase::find_transform( game, id ) : nullptr;
		if ( ! t ) { return; }
		core::math::Quaternion q;
		q.set_yaw_pitch_roll( yaw + ( item == ChaseItem::Slingshot ? 0.f : 0.5f ), pitch + roll_pitch, roll );
		t->transform.set_rotation( q );
		t->transform.set_position( position );
	};

	if ( item != ChaseItem::Slingshot )
	{
		const Vector hand = eye + forward * ( 0.52f - 0.16f * pull ) + right * ( 0.27f + 0.07f * pull + shake ) + up * ( -0.24f + 0.26f * pull );
		if ( item == ChaseItem::Can )    { place( * player.tool.held_can, hand, -0.9f * pull, 1.1f ); }
		else if ( held )                 { place( item == ChaseItem::Firework ? held->firework : held->smoke, hand, -0.9f * pull - ( item == ChaseItem::Firework ? 0.9f : 0.f ), 0.3f ); }
		return;
	}
	if ( ! held ) { return; }

	// パチンコ : 引くほど画面の真ん中へ寄り、ゴムと石が手前へ来る
	constexpr float size = 0.30f;
	const Vector grip = eye + forward * 0.62f + right * ( 0.22f - 0.12f * pull + shake ) + up * ( -0.27f + 0.03f * pull );
	place( held->slingshot, grip, 0.f, 0.f );

	const Vector top = grip + up * ( 0.44f * size );
	const Vector pouch = top - forward * ( 0.03f + 0.20f * pull ) - up * ( 0.01f + 0.05f * pull );
	if ( player.tool.stone_count > 0 ) { place( held->stone, pouch, 0.f, 0.f ); }

	for ( int i = 0; i < 2; ++i )
	{
		auto* band = held->bands[ i ] ? chase::find_transform( game, held->bands[ i ] ) : nullptr;
		if ( ! band ) { continue; }
		const Vector from = top + right * ( ( i == 0 ? -0.25f : 0.25f ) * size );
		const Vector to = pouch - from;
		const float length = to.length();
		const float band_yaw = std::atan2( to.x(), to.z() ), band_pitch = - std::atan2( to.y(), std::hypot( to.x(), to.z() ) );
		core::math::Quaternion q;
		q.set_yaw_pitch_roll( band_yaw, band_pitch, 0.f );
		const float thick = 0.008f - 0.003f * pull;
		const Vector band_up( std::sin( band_pitch ) * std::sin( band_yaw ), std::cos( band_pitch ), std::sin( band_pitch ) * std::cos( band_yaw ) );
		band->transform.set_rotation( q );
		band->transform.set_position( from + to * 0.5f - band_up * ( thick * 0.5f ) );
		band->scale = Vector( thick, thick, length );
	}
}

} // namespace blue_sky::ecs
