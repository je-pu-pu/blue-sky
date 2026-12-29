#include "FallViewSystem.h"

#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <cmath>
#include <common/math.h>

namespace blue_sky::ecs
{

void FallViewSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;

	constexpr float slow = 4.5f, fast = 16.f;    // 風を感じはじめる速さ（約 1m 落ちたとき。跳んだだけでは鳴らない）と、いちばん強くなる速さ (m/s)
	constexpr float widen = 0.45f;               // いちばん速いとき、画面に写る広さが何割増えるか
	const float dt = time_manager_->get_delta_time();
	const bool is_falling = game.is_playing() && ! player.fps.is_grounded && player.hiding.phase == HidingComponent::Phase::None;
	const float goal = is_falling ? std::clamp( ( player.fps.fall_speed - slow ) / ( fast - slow ), 0.f, 1.f ) : 0.f;

	auto& rush = player.view.fall_rush;
	const bool was_blowing = rush > 0.f;
	rush = goal > rush ? goal : ( std::max )( goal, rush - dt / 0.25f );    // 着地すると、すぐにおさまる

	if ( rush > 0.f )       { sound_request::keep( player.entity, "fall-wind", player.get_position(), 0.15f + 0.85f * rush ); }
	else if ( was_blowing ) { sound_request::stop( player.entity, "fall-wind" ); }
	if ( rush <= 0.f ) { return; }

	const float half = std::atan( std::tan( ::math::degree_to_radian( player.camera.fov * 0.5f ) ) * ( 1.f + widen * rush ) );
	player.camera.fov = half * 2.f * 180.f / 3.14159265f;

	const float clock = game.run.clock;
	player.fps.roll += 0.022f * rush * rush * ( std::sin( clock * 23.f ) + 0.6f * std::sin( clock * 37.f + 1.f ) );
}

} // namespace blue_sky::ecs
