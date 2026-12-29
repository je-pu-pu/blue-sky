#include "BinocularsSystem.h"

#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>
#include <common/math.h>

namespace blue_sky::ecs
{

void BinocularsSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& run = game.run;
	auto& player = game.player;

	// 双眼鏡を選んで左クリックすると目に当て、もう一度押すと下ろす。のぞいている間は、ホイールで倍率を変える
	constexpr float zooms[] = { 3.f, 6.f, 10.f };
	constexpr float raise_time = 0.22f;
	const float dt = time_manager_->get_delta_time();

	// 走る・跳ぶ・隠れる・撃たれる・道具を替えると、下ろす
	const bool can_look = player.tool.selected == ChaseItem::Binoculars && run.end == ChaseRunComponent::End::None && player.hiding.phase == HidingComponent::Phase::None && player.fps.is_grounded && ! player.posture.stamina.is_running && player.health.slow_timer <= 0.f;
	const bool was_looking = player.tool.is_looking;
	if ( ! can_look )            { player.tool.is_looking = false; }
	else if ( player.input.use ) { player.tool.is_looking = ! player.tool.is_looking; }
	if ( player.tool.is_looking != was_looking )
	{
		sound_request::play( player.entity, player.tool.is_looking ? "binoculars-up" : "binoculars-down" );
		if ( player.tool.is_looking ) { player.tool.zoom_step = 0; player.tool.zoom = zooms[ 0 ]; }
	}

	if ( player.tool.is_looking && player.input.wheel != 0 )
	{
		const int step = std::clamp( player.tool.zoom_step + ( player.input.wheel > 0 ? 1 : -1 ), 0, static_cast< int >( std::size( zooms ) ) - 1 );
		if ( step != player.tool.zoom_step ) { player.tool.zoom_step = step; sound_request::play( player.entity, "binoculars-zoom" ); }
	}

	player.tool.binoculars = std::clamp( player.tool.binoculars + ( player.tool.is_looking ? dt : -dt ) / raise_time, 0.f, 1.f );
	player.tool.zoom += ( zooms[ player.tool.zoom_step ] - player.tool.zoom ) * ( 1.f - std::exp( - dt * 14.f ) );

	// 視野は、画面に大きく写る割合（tan）で決める。目に当てる途中は、その間をなめらかに通る
	// パチンコを引いて狙う間は、少しだけ寄る（遠くの背中のスイッチを狙えるように）
	const float aim = player.tool.is_charging && player.tool.charge_item == ChaseItem::Slingshot ? player.tool.charge : 0.f;
	player.tool.sling_zoom += ( aim - player.tool.sling_zoom ) * ( 1.f - std::exp( - dt * 9.f ) );
	const float magnify = std::pow( player.tool.zoom, player.tool.binoculars * player.tool.binoculars * ( 3.f - 2.f * player.tool.binoculars ) ) * ( 1.f + 1.1f * player.tool.sling_zoom );
	const float half = std::atan( std::tan( ::math::degree_to_radian( player.tool.default_fov * 0.5f ) ) / magnify );
	player.camera.fov = half * 2.f * 180.f / 3.14159265f;
	player.fps.look_rate = 1.f / magnify;
}

} // namespace blue_sky::ecs
