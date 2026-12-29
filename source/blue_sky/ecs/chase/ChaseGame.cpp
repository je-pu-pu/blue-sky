#include "ChaseGame.h"

#include <blue_sky/ecs/chase/Replay.h>

#include <blue_sky/DebugLog.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/component/chase/DebrisComponent.h>
#include <blue_sky/ecs/component/chase/NoisePropComponent.h>
#include <blue_sky/ecs/component/chase/NoisePropSize.h>
#include <blue_sky/ecs/component/chase/ClimbComponent.h>
#include <blue_sky/ecs/component/chase/RideComponent.h>
#include <blue_sky/ecs/component/HaloComponent.h>
#include <blue_sky/ecs/component/chase/CoinComponent.h>
#include <blue_sky/ecs/component/chase/ToolPickupComponent.h>
#include <blue_sky/ecs/component/chase/ThrownItemComponent.h>

#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs::chase
{

using core::math::Vector;

std::optional< Game > find_game( core::ecs::EntityManager& entity_manager )
{
	ChaseStageComponent* stage = nullptr;
	ChaseRunComponent* run = nullptr;
	entity_manager.for_each< ChaseStageComponent, ChaseRunComponent >( [&] ( core::ecs::EntityId, ChaseStageComponent& s, ChaseRunComponent& r ) { stage = & s; run = & r; } );
	if ( ! stage ) { return std::nullopt; }

	auto* p = entity_manager.find( stage->player_id );
	if ( ! p ) { return std::nullopt; }

	std::optional< Game > game( Game{ entity_manager, * stage, * run, Player{
		p,
		* p->get_component< core::ecs::TransformComponent >(),
		* p->get_component< core::ecs::CameraComponent >(),
		* p->get_component< core::ecs::RigidBodyComponent >(),
		* p->get_component< FpsPlayerComponent >(),
		* p->get_component< PerceivableComponent >(),
		* p->get_component< HealthComponent >(),
		* p->get_component< PostureComponent >(),
		* p->get_component< HidingComponent >(),
		* p->get_component< ToolComponent >(),
		* p->get_component< FocusComponent >(),
		* p->get_component< ViewMoveComponent >(),
		p->get_component< ChaseInputComponent >()->input
	} } );

	for ( const auto id : stage->enemies )
	{
		auto* e = entity_manager.find( id );
		if ( ! e ) { continue; }

		game->enemies.push_back( Enemy{
			game->enemies.size(),
			e,
			* e->get_component< core::ecs::TransformComponent >(),
			* e->get_component< PerceptionComponent >(),
			* e->get_component< AlertComponent >(),
			* e->get_component< PatrolComponent >(),
			* e->get_component< PursuitComponent >(),
			* e->get_component< FootingComponent >(),
			* e->get_component< GunComponent >(),
			* e->get_component< VoiceComponent >(),
			* e->get_component< RobotBodyComponent >(),
			e->get_component< SentryComponent >()
		} );
	}
	return game;
}

core::ecs::TransformComponent* find_transform( Game& game, core::ecs::EntityId id )
{
	auto* entity = game.entity_manager.find( id );
	return entity ? entity->get_component< core::ecs::TransformComponent >() : nullptr;
}

bool is_open_to_player( const core::physics::PhysicsManager& physics, const Player& player, const Vector& from, const Vector& point )
{
	// プレイヤー自身の剛体だけを通り抜けて、point まで調べる。手前で止めると、体を寄せた壁の裏でも見つかり、撃たれてしまう
	return ! physics.ray_test_closest( from, point, & player.body.handle ).hit;
}

std::optional< float > find_floor( const core::physics::PhysicsManager& physics, const Player& player, const Vector& from, float depth )
{
	const auto floor = physics.ray_test_closest( from, from - Vector( 0.f, depth, 0.f ), & player.body.handle );
	return floor.hit ? std::optional< float >( floor.point.y() ) : std::nullopt;
}

void teleport( Player& player, const Vector& feet )
{
	// 剛体の原点は足元から offset ぶん上
	auto& handle = player.body.handle;
	if ( handle.is_valid() )
	{
		core::math::Transform t;
		t.set_identity();
		t.set_position( feet + player.body.offset );

		handle.set_world_transform( t );
		handle.set_motion_state_transform( t );
		handle.set_linear_velocity( Vector( 0.f, 0.f, 0.f ) );
		handle.set_angular_velocity( Vector( 0.f, 0.f, 0.f ) );
		handle.clear_forces();
		handle.activate( true );
	}

	player.transform.transform.set_position( feet );
}

void set_crouched( core::physics::PhysicsManager& physics, Player& player, bool is_crouched )
{
	if ( is_crouched == player.posture.is_crouched ) { return; }
	player.posture.is_crouched = is_crouched;
	if ( player.body.handle.is_valid() ) { sound_request::play( player.entity, "crouch" ); }

	// 体の当たりを低くする（1.6m → 0.9m）。剛体は、消しておくと次の PhysicsSystem の更新で今の位置に作り直される
	auto* rb = & player.body;
	rb->shape_size = Vector( 0.3f, is_crouched ? 0.3f : 1.f, 0.f );
	rb->offset     = Vector( 0.f, is_crouched ? 0.45f : 0.8f, 0.f );
	if ( ! rb->handle.is_valid() ) { return; }

	physics.destroy_rigid_body( rb->handle );
	core::math::Quaternion upright;    // 視点の傾きのまま作ると、体が傾いてしまう。視点の向きは FpsPlayerControlSystem が入れ直す
	upright.set_yaw_pitch_roll( 0.f, 0.f, 0.f );
	player.transform.transform.set_rotation( upright );
}

void begin_view_move( Player& player, float time )
{
	player.view.from = player.get_eye();
	player.view.from_yaw   = player.fps.yaw;
	player.view.from_pitch = player.fps.pitch;
	player.view.timer = player.view.time = time;
}

void begin_hiding( Game& game, std::size_t hideout )
{
	auto& stage = game.stage;
	auto& player = game.player;
	auto& enemies = game.enemies;

	player.hiding.hideout = hideout;
	player.hiding.phase = HidingComponent::Phase::Entering;
	player.hiding.timer = 0.45f;
	begin_view_move( player, player.hiding.timer );
	player.hiding.is_seen = false;
	for ( auto& enemy : enemies )
	{
		player.hiding.is_seen = player.hiding.is_seen || ( enemy.pursuit.has_just_seen( 0.4f ) && enemy.alert.state >= ai::AlertState::Searching );
	}
	sound_request::play( player.entity, stage.hideouts[ hideout ].is_soft ? "hide-boxes" : "hide-locker" );
}

bool has_room( const Game& game, std::size_t hideout )
{
	constexpr int capacity = 2;
	return std::count_if( game.enemies.begin(), game.enemies.end(), [&] ( const Enemy& e ) { return e.pursuit.stashed == hideout; } ) < capacity;
}

void stash_carried( Game& game, std::size_t hideout )
{
	auto& player = game.player;
	const auto& h = game.stage.hideouts[ hideout ];
	for ( auto& enemy : game.enemies )
	{
		if ( player.tool.carried != static_cast< core::ecs::EntityId >( enemy.entity->get_id() ) ) { continue; }
		enemy.pursuit.stashed = hideout;
		// 板の陰は、外から見えている形のまま、足元に置く。閉まる物は、中に入って見えなくなる
		const Vector inside( ( h.rect.min_x + h.rect.max_x ) * 0.5f, h.floor, ( h.rect.min_z + h.rect.max_z ) * 0.5f );
		enemy.transform.transform.set_position( h.kind == chase_stage::HideoutKind::Tin ? inside : Vector( 0.f, -1000.f, 0.f ) );
	}
	player.tool.carried.reset();
	sound_request::play( player.entity, h.is_soft ? "hide-boxes" : "hide-locker" );
}

void say( Game& game, Enemy& enemy, const char_t* line )
{
	auto& run = game.run;

	if ( ! enemy.voice.line.empty() ) { sound_request::stop( enemy.entity, enemy.voice.get_sound_name( enemy.voice.line ).c_str() ); }

	enemy.voice.line = line;
	enemy.voice.talk_timer = std::uniform_real_distribution< float >( 0.8f, 1.2f )( run.random );    // 次までの長さは EnemyVoiceSystem が、状態に合わせて足す
	run.quiet_timer = 1.6f;
	sound_request::play_at( enemy.entity, enemy.voice.get_sound_name( line ).c_str(), enemy.transform.transform.get_position() + Vector( 0.f, 1.4f, 0.f ) );
}

void neutralize( Enemy& enemy )
{
	// しゃべりかけた言葉が切れる（追っている間の声も）
	sound_request::stop( enemy.entity, enemy.voice.get_sound_name( enemy.voice.line.empty() ? "chasing" : enemy.voice.line ).c_str() );
	sound_request::play_at( enemy.entity, "neutralize", enemy.transform.transform.get_position() );

	// もう 1 体が、倒れているのに気づくのは EnemySenseSystem
	enemy.perception.downed = true;
	enemy.pursuit.wary_timer = 0.f;
	enemy.alert.awareness = 0.f;
	enemy.alert.state = ai::AlertState::Unaware;
}

void investigate( Enemy& enemy, const Vector& position )
{
	// 門番 : 持ち場を離れず、しばらくそちらへ目をそらす
	if ( enemy.is_gatekeeper() )
	{
		enemy.sentry->distracted_timer = SentryComponent::distracted_time;
		enemy.perception.last_seen_position = position;
		enemy.perception.has_last_seen = true;
		enemy.alert.awareness = 0.5f;
		enemy.alert.state = ai::AlertState::Suspicious;
		return;
	}

	enemy.pursuit.since_detected = 0.6f;
	enemy.pursuit.has_sensed = false;
	enemy.pursuit.known_position = enemy.perception.last_seen_position = position;
	enemy.perception.has_last_seen = true;
	enemy.pursuit.has_arrived = false;
	enemy.pursuit.search_time = enemy.pursuit.approach_time = enemy.pursuit.stuck_time = 0.f;
	enemy.pursuit.searched.clear();
	enemy.pursuit.peek = SIZE_MAX;
	enemy.alert.awareness = 0.69f;
	enemy.alert.state = ai::AlertState::Searching;
}

void raise_alarm( Game& game, const string_t& cause, const Vector& position )
{
	auto& run = game.run;
	auto& player = game.player;
	auto& enemies = game.enemies;

	if ( run.is_alarm_raised ) { return; }

	// 警報は 1 回だけ。鳴った後は仕掛けが切れる
	run.is_alarm_raised = true;
	run.alarm_cause = cause;
	debug_log( "[追いかけっこ] 警報 : " + cause );

	run.gate_timer = game.stage.gate_time;
	run.is_gate_request = run.wants_gate_closed = true;
	run.alarm_hold_timer = 0.6f;    // 敵は少し立ち止まる（逃げる向きを選ぶ間を作る）
	sound_request::play( player.entity, "gate-close" );
	sound_request::play_at( player.entity, "alarm", position );

	for ( auto& enemy : enemies )
	{
		if ( enemy.perception.downed ) { continue; }    // スイッチを切られたロボットは、警報でも起きない
		if ( enemy.is_gatekeeper() ) { continue; }    // 門番は、よそで何が起きても、持ち場を守り続ける
		if ( ! game.stage.is_alarm_heard( position, enemy.footing.position ) ) { continue; }    // 広いステージでは、遠くの敵は持ち場を離れない

		auto* perception = & enemy.perception;
		auto* alert      = & enemy.alert;

		if ( enemy.pursuit.since_detected > 0.6f ) { enemy.pursuit.has_sensed = false; }
		enemy.pursuit.known_position = position;
		enemy.pursuit.since_detected = ( std::min )( enemy.pursuit.since_detected, 0.6f );    // 場所は伝わったが、姿を見たわけではない
		perception->last_seen_position = position;
		perception->has_last_seen = true;
		alert->awareness = 1.f;
		alert->state = ai::AlertState::Alarmed;
	}
}

void record_notice( Game& game, const Enemy* enemy, const string_t& sound )
{
	auto& run = game.run;
	if ( run.notices.size() < game.enemies.size() ) { run.notices.resize( game.enemies.size() ); }
	auto& notice = enemy ? run.notices[ enemy->index ] : run.trap_notice;
	notice.is_valid = true;
	notice.place = game.player.get_position();
	notice.enemy.reset();
	if ( enemy ) { notice.enemy = enemy->index; }
	notice.is_heard = enemy && ! sound.empty();
	notice.sound = sound;
	notice.after = { replay::get_moment( game ) };
}

namespace
{

/// 負けたときに見せ直す瞬間を選ぶ。ほかのロボットに気づかれた瞬間は、負けた理由に見えないので出さない
void choose_notice( Game& game )
{
	auto& run = game.run;
	run.notice = {};
	if ( game.player.health.hp <= 0.f && ! game.player.health.is_shot_down ) { return; }    // 落ちて倒れた : ロボットのせいではない

	const bool has_own = run.attacker < run.notices.size() && run.notices[ run.attacker ].is_valid;
	run.notice = has_own ? run.notices[ run.attacker ] : run.trap_notice;    // どちらも無ければ、見せ直さない
}

} // namespace

void begin_run_end( Game& game, ChaseRunComponent::End kind )
{
	auto& stage = game.stage;
	auto& run = game.run;
	auto& player = game.player;
	auto& enemies = game.enemies;

	if ( run.end != ChaseRunComponent::End::None ) { return; }

	run.end = kind;
	run.end_timer = 1.2f;

	if ( player.hiding.phase != HidingComponent::Phase::None )
	{
		// 隠れ場所から引き出される
		const auto& h = stage.hideouts[ player.hiding.hideout ];
		begin_view_move( player, 0.3f );
		player.hiding.phase = HidingComponent::Phase::None;
		const Vector ppos = player.get_position();
		teleport( player, Vector( h.exit.x, h.exit.y, h.exit.z ) );
		player.camera.eye_offset += ppos - player.get_position();
	}
	else if ( kind != ChaseRunComponent::End::Escaped )
	{
		begin_view_move( player, 0.3f );
	}
	run.end_position = player.get_position();

	for ( auto& enemy : enemies )
	{
		sound_request::stop( enemy.entity, enemy.voice.get_sound_name( "chasing" ).c_str() );
		sound_request::stop( enemy.entity, enemy.voice.get_sound_name( "aim" ).c_str() );
		enemy.gun.is_aiming = false;
		enemy.patrol.move_speed = 0.f;
	}
}

void fail_run( Game& game )
{
	auto& run = game.run;
	auto& player = game.player;
	auto& enemies = game.enemies;

	if ( ! game.is_playing() ) { return; }

	const bool is_high = player.get_position().y() > 2.f;
	const string_t cause = run.alarm_cause.empty() ? "" : "　気づかれた理由 : " + run.alarm_cause;
	run.caught_text = player.health.hp > 0.f ? "捕まった。" + cause : player.health.is_shot_down ? ( is_high ? "屋根の上で撃たれて倒れた。" : "撃たれて倒れた。" ) + cause : string_t( "高い所から落ちて倒れた。" );
	debug_log( string_t( "[追いかけっこ] " ) + ( run.has_item ? "盗んだ後 : " : "盗む前 : " ) + run.caught_text );
	sound_request::play( player.entity, "down" );
	if ( player.health.hp > 0.f ) { say( game, enemies[ run.attacker ], "caught" ); }
	choose_notice( game );
	begin_run_end( game, player.health.hp > 0.f ? ChaseRunComponent::End::Caught : ChaseRunComponent::End::Down );
}

namespace
{

/// 投げた物を片付け、落ちている石を戻す
void reset_thrown_items( Game& game )
{
	const Vector underground( 0.f, -1000.f, 0.f );
	game.entity_manager.for_each< ThrownItemComponent, core::ecs::TransformComponent >( [&] ( core::ecs::EntityId, ThrownItemComponent& item, core::ecs::TransformComponent& transform )
	{
		item.phase = ThrownItemComponent::Phase::Rest;
		item.noise_timer = 0.f;
		item.effect.reset();
		transform.transform.set_position( underground );
	} );
	game.entity_manager.for_each< ToolPickupComponent, core::ecs::TransformComponent >( [&] ( core::ecs::EntityId, ToolPickupComponent& stone, core::ecs::TransformComponent& transform )
	{
		stone.is_taken = false;
		transform.transform.set_position( stone.home );
		for ( std::size_t i = 0; i < stone.extras.size(); ++i ) { if ( auto* t = find_transform( game, stone.extras[ i ] ) ) { t->transform.set_position( stone.extra_homes[ i ] ); } }
	} );
}

/// 硬貨を、最初の所へ戻す
void reset_coins( Game& game )
{
	if ( auto* purse = game.player.entity->get_component< CoinPurseComponent >() ) { * purse = {}; }
	game.entity_manager.for_each< CoinComponent, core::ecs::TransformComponent, HaloComponent >( [&] ( core::ecs::EntityId, CoinComponent& coin, core::ecs::TransformComponent& transform, HaloComponent& halo )
	{
		coin.is_taken = false;
		coin.fly_timer = 0.f;
		halo.power = coin.glow;
		transform.transform.set_position( coin.home );
	} );
}

/// 空き缶と植木鉢を、最初の所へ戻す
void reset_noise_props( Game& game )
{
	game.entity_manager.for_each< NoisePropComponent, core::ecs::TransformComponent >( [&] ( core::ecs::EntityId, NoisePropComponent& prop, core::ecs::TransformComponent& transform )
	{
		prop.velocity = Vector( 0.f, 0.f, 0.f );
		prop.is_moving = prop.is_broken = prop.is_held = false;
		prop.yaw = prop.home_yaw;
		prop.roll = prop.touch_timer = prop.noise_timer = 0.f;
		transform.transform.set_position( prop.home );
		transform.scale = prop.kind == NoisePropComponent::Kind::Can
			? Vector( noise_prop::can_length, noise_prop::can_radius * 2.f, noise_prop::can_radius * 2.f )
			: Vector( noise_prop::pot_radius * 2.f, noise_prop::pot_height, noise_prop::pot_radius * 2.f );

		for ( const auto id : prop.shards )
		{
			auto* shard = game.entity_manager.find( id );
			if ( ! shard ) { continue; }
			shard->get_component< DebrisComponent >()->is_moving = false;
			shard->get_component< core::ecs::TransformComponent >()->transform.set_position( Vector( 0.f, -1000.f, 0.f ) );
		}
	} );
}

} // namespace

void reset( core::physics::PhysicsManager& physics, Game& game )
{
	auto& stage = game.stage;
	auto& run = game.run;
	auto& player = game.player;
	auto& enemies = game.enemies;

	teleport( player, stage.spawn );
	player.tool.carried.reset();
	player.tool.umbrella_count = ToolComponent::umbrella_start;
	player.tool.umbrella_spread = 0.f;
	player.tool.firework_count = ToolComponent::firework_start;
	player.tool.smoke_count = ToolComponent::smoke_start;
	player.tool.stone_count = 0;
	player.tool.held_can.reset();
	player.tool.is_charging = false;
	player.tool.charge = 0.f;
	if ( player.tool.selected == ChaseItem::Can ) { player.tool.selected = ChaseItem::None; }
	if ( auto* ride = player.entity->get_component< RideComponent >() ) { ride->line.reset(); }
	if ( auto* climb = player.entity->get_component< ClimbComponent >() ) { climb->is_climbing = false; }
	reset_noise_props( game );
	reset_thrown_items( game );
	reset_coins( game );
	player.health.hp = player.health.max;
	player.health.fall_flash = 0.f;
	player.fps.fall_speed = 0.f;
	player.fps.landing_impact = 0.f;
	player.fps.umbrella_open = false;
	player.fps.fly_fuel = player.fps.fly_fuel_max;

	run.has_item = false;
	run.gate_timer = 0.f;
	run.is_gate_request = true;
	run.wants_gate_closed = false;
	run.is_alarm_raised = false;
	run.alarm_hold_timer = 0.f;
	run.alarm_cause.clear();
	run.notice = run.trap_notice = {};
	run.notices.clear();
	run.recent.clear();
	run.rewind.clear();
	run.is_replaying = false;
	player.posture.roof_noise_radius = 0.f;
	player.view.timer = player.view.fall_rush = 0.f;
	sound_request::stop( player.entity, "fall-wind" );
	player.hiding.shutter = 0.f;
	player.tool.hint_timer = player.tool.sling_zoom = player.tool.arm_strain = 0.f;
	run.steal_timer = 0.f;
	std::fill( run.gate_shift.begin(), run.gate_shift.end(), 0.f );
	player.camera.eye_offset = Vector( 0.f, 1.5f, 0.f );
	run.attacker = 0;
	player.posture.is_on_plank = false;
	player.posture.floor_step = 0.f;
	player.health.hurt_timer = 0.f;
	player.hiding.phase = HidingComponent::Phase::None;
	player.perceivable.is_hidden = false;
	player.health.miss_flash = 0.f;
	player.health.is_shot_down = false;
	player.fps.move_speed = chase_run::walk_speed;
	player.posture.lean = 0.f;
	player.posture.crouch = 0.f;
	set_crouched( physics, player, false );
	player.posture.wants_crouch = false;
	player.fps.can_sprint = true;
	player.fps.controls_sprint = true;
	player.fps.is_sprinting = false;
	player.posture.stamina = {};
	player.tool.is_looking = false;
	player.tool.binoculars = 0.f;
	player.camera.fov = player.tool.default_fov;
	player.fps.look_rate = 1.f;
	player.posture.breath_timer = 0.f;
	player.fps.roll = 0.f;
	player.posture.prev_position = stage.spawn;

	player.fps.sprint_multiplier = chase_run::run_start_speed / chase_run::walk_speed;
	player.fps.yaw = stage.spawn_yaw;
	player.fps.pitch = stage.spawn_pitch;

	// box-1x1x1 は底面原点。1 辺 0.5 なので、中心を合わせるには底を 0.25 下げる
	if ( auto* item = find_transform( game, stage.item_id ) )
	{
		item->transform.set_position( stage.item_position - Vector( 0.f, 0.25f, 0.f ) );
		item->scale = stage.item_scale;
	}

	for ( auto& enemy : enemies )
	{
		enemy.alert.awareness    = 0.f;
		enemy.pursuit.has_sensed = enemy.pursuit.has_called_out = false;
		enemy.pursuit.notice_timer = enemy.pursuit.wary_timer = 0.f;
		enemy.alert.state        = ai::AlertState::Unaware;
		enemy.alert.search_timer = 0.f;
		enemy.footing.prev_position = enemy.pursuit.home;
		enemy.footing.step_distance = 0.f;
		enemy.pursuit.prev_state = 0;
		enemy.pursuit.search_time = 0.f;
		enemy.pursuit.look_timer = 0.f;
		enemy.pursuit.searched.clear();
		enemy.pursuit.empty_time = 0.f;
		enemy.pursuit.was_chasing = enemy.pursuit.has_arrived = enemy.pursuit.is_reachable = false;
		enemy.pursuit.approach_time = enemy.pursuit.stuck_time = enemy.gun.react_timer = enemy.footing.fall_speed = enemy.footing.land_timer = enemy.pursuit.stall_time = enemy.gun.no_aim_timer = 0.f;
		enemy.footing.was_airborne = enemy.pursuit.is_stall_logged = enemy.gun.is_shooting = false;
		enemy.gun.lost_aim_time = 0.f;
		enemy.pursuit.climb_goal.reset();
		enemy.pursuit.peek = SIZE_MAX;
		enemy.pursuit.stashed.reset();
		enemy.pursuit.reach_position = Vector( 0.f, -100.f, 0.f );
		enemy.voice.talk_timer = 0.4f + 0.3f * static_cast< float >( enemy.index );
		enemy.pursuit.since_detected = enemy.pursuit.unsensed_time = 100.f;
		enemy.pursuit.cause.clear();
		sound_request::stop( enemy.entity, enemy.voice.get_sound_name( "chasing" ).c_str() );
		sound_request::stop( enemy.entity, enemy.voice.get_sound_name( "hum" ).c_str() );
		enemy.voice.is_humming = false;
		enemy.pursuit.reach_timer = 0.f;
		if ( enemy.sentry ) { enemy.sentry->post = 0; enemy.sentry->post_timer = enemy.sentry->distracted_timer = 0.f; }
		enemy.gun.aim_timer = enemy.gun.shot_hold_timer = enemy.body.arm = enemy.gun.recoil = enemy.gun.bullet_timer = 0.f;
		enemy.gun.burst_left = 0;
		enemy.gun.is_aiming = false;

		enemy.transform.transform.set_position( enemy.pursuit.home );

		enemy.perception.downed = false;
		enemy.perception.has_last_seen = false;
		enemy.perception.target_visible = false;

		if ( ! enemy.sentry ) { enemy.patrol.waypoints = enemy.pursuit.route; }
		enemy.patrol.current = 0;
		enemy.patrol.wait_timer = 0.f;
		enemy.patrol.jump_timer = -1.f;
		enemy.patrol.passed_via = SIZE_MAX;
		enemy.patrol.is_falling = enemy.patrol.is_led = false;
		enemy.patrol.path.clear();
		enemy.patrol.path_flags.clear();
		enemy.patrol.current_path_point = 0;
	}
}

} // namespace blue_sky::ecs::chase
