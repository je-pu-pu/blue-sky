#include "PlayerNoiseSystem.h"

#include <Scene/ChaseStageLayout.h>
#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void PlayerNoiseSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& stage = game.stage;
	auto& run = game.run;
	auto& player = game.player;

	const float  dt   = time_manager_->get_delta_time();
	const Vector ppos = player.get_position();

	if ( player.input.jump && player.fps.is_grounded ) { sound_request::play( player.entity, "jump" ); }

	if ( ! game.is_playing() )
	{
		player.perceivable.emitting_noise = player.posture.stamina.is_running;
		player.perceivable.noise_loudness = 1.5f;
		return;
	}

	// 敵に聞こえる音。走ると速いが足音で居場所が分かる。歩けば静か（立ち止まっていれば、走るキーを押していても鳴らない）
	auto* pv = & player.perceivable;
	const Vector moved = ppos - player.posture.prev_position;
	const bool is_moving  = std::hypot( moved.x(), moved.z() ) > 0.5f * dt;
	const bool is_running = player.posture.stamina.is_running && is_moving;
	player.posture.is_moving = is_moving;
	const bool is_high    = ppos.y() > 2.f;
	const bool is_grounded = player.fps.is_grounded;

	// 跳んだ後は、上向きの速さが増えないようにする（角に当たって高い屋根へ跳ね上がるのを防ぐ）
	player.posture.rise_limit = is_grounded ? 3.5f : ( std::max )( 0.f, player.posture.rise_limit - 9.8f * dt );
	if ( auto* rb = & player.body; rb->handle.is_valid() && ! player.fps.fly_enabled )
	{
		Vector v = physics_manager_->get_rigid_body_linear_velocity( rb->handle );
		if ( v.y() > player.posture.rise_limit + 0.3f )
		{
			v.set_y( player.posture.rise_limit + 0.3f );
			physics_manager_->set_rigid_body_linear_velocity( rb->handle, v );
		}
	}

	player.posture.is_on_plank = false;
	for ( const auto& p : stage.planks ) { player.posture.is_on_plank = player.posture.is_on_plank || ( p.rect.contains( ppos.x(), ppos.z(), 0.1f ) && ppos.y() > p.low.y - 0.1f && ppos.y() < p.high.y + 0.3f ); }
	for ( const auto& b : stage.beams ) { player.posture.is_on_plank = player.posture.is_on_plank || ( b.rect.contains( ppos.x(), ppos.z(), 0.1f ) && std::abs( ppos.y() - b.top ) < 0.3f ); }
	const bool is_on_plate = ppos.y() < 0.3f && is_grounded && std::any_of( stage.noisy_floors.begin(), stage.noisy_floors.end(), [&] ( const chase_stage::Rect& r ) { return r.contains( ppos.x(), ppos.z() ); } );

	pv->emitting_noise = ( is_running && ! is_high ) || ( is_on_plate && is_moving );
	pv->noise_loudness = is_running ? 1.f : player.posture.is_crouched ? 0.3f : 0.75f;    // 走ると 10m、鉄板を歩くと 7.5m、しゃがんで歩くと 3m。区画が狭いので、ほかのステージ（15m）より短くする
	player.posture.noise_sound = is_on_plate ? "plate" : player.posture.is_on_plank ? "creak" : is_high ? "step-roof-1" : "step-stone-1";
	player.posture.noise_cause = is_on_plate ? "鉄板を踏む音を聞かれた" : "走る足音を聞かれた";

	// 屋根の上の音は、敵の動き方が違う（真下ではなく、見える所へ回る）ので分けて扱う。品物を持つと、歩いても響く
	player.posture.roof_noise_radius = ! is_high || ! is_moving || ! is_grounded ? 0.f : is_running ? 12.f : run.has_item ? 8.f : player.posture.is_on_plank ? 5.f : 0.f;
	if ( player.posture.is_crouched ) { player.posture.roof_noise_radius *= 0.4f; }    // しゃがんで歩くと、足音が小さい

	// 自分の足音。走ると大きく、しゃがむと小さい（敵に届く広さと、耳に聞こえる大きさをそろえる）
	if ( is_grounded && is_moving && ! is_on_plate )
	{
		player.posture.foot_distance += std::hypot( moved.x(), moved.z() );
		if ( player.posture.foot_distance >= ( is_running ? 1.9f : player.posture.is_crouched ? 1.0f : 1.35f ) )
		{
			player.posture.foot_distance = 0.f;
			play_footstep( game, is_running ? 1.f : player.posture.is_crouched ? 0.2f : is_high && run.has_item ? 0.75f : 0.45f );
		}
	}

	// 板はきしみ、鉄板は響く（進んだ距離で鳴らす）
	if ( ( player.posture.is_on_plank || is_on_plate ) && is_grounded && is_moving )
	{
		if ( player.posture.floor_step <= 0.f ) { sound_request::play( player.entity, player.posture.is_on_plank ? "creak" : "plate" ); player.posture.floor_step = 0.7f; }
		player.posture.floor_step -= std::hypot( moved.x(), moved.z() );
	}
	else if ( ! player.posture.is_on_plank && ! is_on_plate )
	{
		player.posture.floor_step = 0.f;
	}

	player.posture.prev_position = ppos;
}

void PlayerNoiseSystem::play_footstep( chase::Game& game, float volume ) const
{
	auto& stage = game.stage;
	auto& player = game.player;

	// 立っている所で音が変わる : 鉄の階段・屋根・敷石（板と鉄板は update() が鳴らす）
	const Vector p = player.get_position();
	const bool is_on_stairs = p.y() > 0.05f && std::any_of( stage.stairs.begin(), stage.stairs.end(), [&] ( const chase_stage::Rect& r ) { return r.contains( p.x(), p.z(), 0.1f ); } );
	player.posture.foot_count = ( player.posture.foot_count + 1 ) % 3;
	const string_t name = string_t( is_on_stairs ? "step-iron-" : p.y() > 2.f ? "step-roof-" : "step-stone-" ) + std::to_string( player.posture.foot_count + 1 );
	sound_request::play_at_volume( player.entity, name.c_str(), volume );
}

} // namespace blue_sky::ecs
