#include "PlayerNoiseSystem.h"

#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;
using floor_kind::Floor;
using floor_kind::Step;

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

	// 床の素材と動き方で、音も、敵に届く距離も変わる
	const auto floor = floor_kind::get_floor( stage, ppos );
	const auto step = is_running ? Step::Run : player.posture.is_crouched ? Step::Sneak : Step::Walk;
	const float radius = is_moving ? floor_kind::get_noise_radius( floor, step ) : 0.f;

	pv->emitting_noise = ! is_high && radius > 0.f && ( is_running || is_grounded );
	pv->noise_loudness = radius / 10.f;    // 敵の耳は 10m が基準
	player.posture.noise_sound = get_step_name( floor, step, 1 );
	constexpr const char_t* causes[] = { "走る足音を聞かれた", "屋根を走る足音を聞かれた", "板のきしみを聞かれた", "鉄を踏む音を聞かれた", "トタンを踏む音を聞かれた" };
	player.posture.noise_cause = causes[ static_cast< int >( floor ) ];

	// 屋根の上の音は、敵の動き方が違う（真下ではなく、見える所へ回る）ので分けて扱う。品物を持つと、重みで歩いても響く
	const float loaded_radius = run.has_item && is_moving ? ( player.posture.is_crouched ? 3.2f : 8.f ) : 0.f;
	player.posture.roof_noise_radius = is_high && is_grounded ? ( std::max )( radius, loaded_radius ) : 0.f;

	// 足音（歩幅ごとに鳴らす）
	if ( is_grounded && is_moving )
	{
		const float distance = std::hypot( moved.x(), moved.z() );
		player.posture.foot_distance += distance;
		if ( player.posture.foot_distance >= ( is_running ? 1.9f : player.posture.is_crouched ? 1.0f : 1.35f ) )
		{
			player.posture.foot_distance = 0.f;
			player.posture.foot_count = ( player.posture.foot_count + 1 ) % 2;
			sound_request::play_at_volume( player.entity, get_step_name( floor, step, player.posture.foot_count + 1 ).c_str(), step == Step::Run ? 1.f : loaded_radius > 0.f ? 1.f : 0.8f );
		}

		// 板は、足音のほかに、しなってきしむ
		player.posture.floor_step -= distance;
		if ( player.posture.is_on_plank && player.posture.floor_step <= 0.f ) { sound_request::play_at_volume( player.entity, "creak", player.posture.is_crouched ? 0.35f : 0.7f ); player.posture.floor_step = 1.7f; }
	}

	player.posture.prev_position = ppos;
}

string_t PlayerNoiseSystem::get_step_name( Floor floor, Step step, int foot )
{
	constexpr const char_t* steps[] = { "-soft-", "-walk-", "-run-" };
	return string_t( "step-" ) + floor_kind::get_name( floor ) + steps[ static_cast< int >( step ) ] + std::to_string( foot );
}

} // namespace blue_sky::ecs
