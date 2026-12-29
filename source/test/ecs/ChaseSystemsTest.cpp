#include "pch.h"

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/SoundComponent.h>
#include <blue_sky/ecs/system/chase/BalanceSystem.h>
#include <blue_sky/ecs/system/chase/CatchSystem.h>
#include <blue_sky/ecs/system/chase/ChaseRunSystem.h>
#include <blue_sky/ecs/system/chase/EnemyFootstepSystem.h>
#include <blue_sky/ecs/system/chase/EscapeSystem.h>
#include <blue_sky/ecs/system/chase/GateSystem.h>
#include <blue_sky/ecs/system/chase/GunSystem.h>
#include <blue_sky/ecs/system/chase/HealthSystem.h>
#include <blue_sky/ecs/system/chase/InteractSystem.h>
#include <blue_sky/ecs/system/chase/PlayerNoiseSystem.h>
#include <blue_sky/ecs/system/chase/ToolSystem.h>
#include <blue_sky/ecs/system/chase/TrapSystem.h>
#include <blue_sky/ecs/component/chase/NoisePropComponent.h>
#include <blue_sky/ecs/component/chase/NoisePropSize.h>
#include <blue_sky/ecs/system/PerceptionSystem.h>
#include <blue_sky/ecs/system/chase/CanThrowSystem.h>
#include <blue_sky/ecs/system/chase/EnemySenseSystem.h>
#include <blue_sky/ecs/system/chase/NoisePropSystem.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/ecs/system/PhysicsSystem.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>

// ---- 追いかけっこ : System を 1 つずつ動かし、コンポーネントに書かれた結果で確かめる ----

using namespace blue_sky::ecs;
using blue_sky::ai::AlertState;
using core::math::Vector;

namespace
{

struct FakeTime : public core::TimeManager
{
	float get_delta_time() const override { return 1.f / 60.f; }
	float get_total_elapsed_time() const override { return 0.f; }
};

/// 平らな地面に、プレイヤーと敵 1 体（10m 先で、こちらを向いている）だけを置く
struct ChaseFixture
{
	core::physics::PhysicsManager physics;
	FakeTime time;
	core::ecs::EntityManager manager;
	core::ecs::Entity* player = nullptr;
	core::ecs::Entity* enemy = nullptr;

	ChaseFixture()
	{
		manager.add_system< core::ecs::PhysicsSystem >( 0, & physics );
		add_wall( Vector( 0.f, -0.5f, 0.f ), Vector( 40.f, 0.5f, 40.f ) );

		auto* game = manager.create_entity();
		auto* stage = game->add_component< ChaseStageComponent >();
		game->add_component< ChaseRunComponent >();

		player = create( Vector( 0.f, 0.f, 0.f ) );
		player->add_component< core::ecs::CameraComponent >()->eye_offset = Vector( 0.f, 1.5f, 0.f );
		player->add_component< FpsPlayerComponent >()->is_grounded = true;
		player->add_component< PerceivableComponent >();
		player->add_component< HealthComponent >();
		player->add_component< PostureComponent >();
		player->add_component< HidingComponent >();
		player->add_component< ToolComponent >()->thrown_id = get_id( create( Vector( 0.f, -1000.f, 0.f ) ) );
		player->add_component< FocusComponent >();
		player->add_component< ViewMoveComponent >();
		player->add_component< ChaseInputComponent >();
		player->add_component< SoundComponent >();
		auto* body = player->add_component< core::ecs::RigidBodyComponent >();
		body->shape_type = core::physics::RigidBodyShapeType::Capsule;
		body->shape_size = Vector( 0.3f, 1.f, 0.f );
		body->offset = Vector( 0.f, 0.8f, 0.f );
		body->mass = 70.f;
		stage->player_id = get_id( player );

		enemy = create( Vector( 0.f, 0.f, 10.f ) );
		core::math::Quaternion facing;
		facing.set_yaw_pitch_roll( 3.1415926f, 0.f, 0.f );
		enemy->get_component< core::ecs::TransformComponent >()->transform.set_rotation( facing );
		enemy->add_component< PerceptionComponent >()->eye_height = 1.f;
		enemy->add_component< AlertComponent >();
		enemy->add_component< PatrolComponent >();
		enemy->add_component< PursuitComponent >();
		enemy->add_component< FootingComponent >();
		enemy->add_component< GunComponent >()->muzzle = Vector( 0.4f, 1.1f, 9.f );
		enemy->add_component< VoiceComponent >();
		enemy->add_component< RobotBodyComponent >();
		enemy->add_component< SoundComponent >();
		stage->enemies.push_back( get_id( enemy ) );

		auto* firework = create( Vector( 0.f, -1000.f, 0.f ) );
		firework->add_component< PerceivableComponent >();
		stage->firework_id = get_id( firework );
		stage->smoke_id = get_id( create( Vector( 0.f, -1000.f, 0.f ) ) );
		stage->item_id = get_id( create( Vector( 0.f, 1.f, 1.f ) ) );
		stage->item_position = Vector( 0.f, 1.f, 1.f );

		manager.update( 0, 0 );    // 剛体を作る
	}

	static core::ecs::EntityId get_id( const core::ecs::Entity* e ) { return static_cast< core::ecs::EntityId >( e->get_id() ); }

	core::ecs::Entity* create( const Vector& position )
	{
		auto* e = manager.create_entity();
		auto* t = e->add_component< core::ecs::TransformComponent >();
		t->transform.set_identity();
		t->transform.set_position( position );
		return e;
	}

	core::ecs::Entity* add_wall( const Vector& center, const Vector& half )
	{
		auto* e = create( center );
		auto* rb = e->add_component< core::ecs::RigidBodyComponent >();
		rb->shape_type = core::physics::RigidBodyShapeType::Box;
		rb->shape_size = half;
		rb->mass = 0.f;
		return e;
	}

	/// 物を動かしたり足したりした後に、物理の世界へ伝える（進めはしない）
	void sync() { manager.update( 0, 0 ); }

	/// priority の System だけを frames 回動かす
	void run( int priority, int frames = 1 ) { for ( int i = 0; i < frames; ++i ) { manager.update( priority, priority ); } }

	chase::Game game() { return * chase::find_game( manager ); }

	static bool has_sound( const core::ecs::Entity* e, const char* name )
	{
		const auto& r = e->get_component< SoundComponent >()->requests;
		return std::any_of( r.begin(), r.end(), [&] ( const auto& x ) { return x.name == name; } );
	}
};

} // namespace

TEST( ChaseSystemsTest, ステージが無いシーンでは_何もしない )
{
	core::ecs::EntityManager manager;
	manager.add_system< CatchSystem >( 1, nullptr );
	manager.add_system< TrapSystem >( 1 );
	manager.update();

	EXPECT_FALSE( chase::find_game( manager ) );
}

TEST( ChaseSystemsTest, 銃は_構えてから撃つまで間があり_当たると体力が減る )
{
	ChaseFixture f;
	f.manager.add_system< GunSystem >( 1, & f.physics, & f.time );
	auto g = f.game();
	g.enemies[ 0 ].alert.state = AlertState::Alarmed;
	g.enemies[ 0 ].pursuit.prev_state = static_cast< int >( AlertState::Alarmed );
	g.run.random.seed( 1 );

	f.run( 1, 60 );    // 1 秒 : まだ構えているだけ
	EXPECT_TRUE( g.enemies[ 0 ].gun.is_aiming );
	EXPECT_EQ( g.player.health.hp, 100.f );
	EXPECT_TRUE( f.has_sound( f.enemy, "aim-0" ) );

	f.run( 1, 180 );
	EXPECT_LT( g.player.health.hp, 100.f );
	EXPECT_GT( g.player.health.hurt_timer, 0.f );
	EXPECT_TRUE( f.has_sound( f.player, "shot-hit" ) );
}

TEST( ChaseSystemsTest, 銃は_壁の向こうと_隠れている相手を撃たない )
{
	for ( const bool is_wall : { true, false } )
	{
		ChaseFixture f;
		f.manager.add_system< GunSystem >( 1, & f.physics, & f.time );
		auto g = f.game();
		g.enemies[ 0 ].alert.state = AlertState::Alarmed;
		g.enemies[ 0 ].pursuit.prev_state = static_cast< int >( AlertState::Alarmed );
		if ( is_wall ) { f.add_wall( Vector( 0.f, 1.5f, 5.f ), Vector( 5.f, 1.5f, 0.1f ) ); f.sync(); }
		else           { g.player.perceivable.is_hidden = true; }

		f.run( 1, 240 );
		EXPECT_EQ( g.player.health.hp, 100.f );
		EXPECT_FALSE( g.enemies[ 0 ].gun.is_aiming );
	}
}

TEST( ChaseSystemsTest, 体力は_狙われていない間に戻り_無くなると_1_回が終わる )
{
	ChaseFixture f;
	f.manager.add_system< HealthSystem >( 1, & f.time );
	auto g = f.game();

	g.player.health.hp = 50.f;
	g.enemies[ 0 ].gun.is_aiming = true;
	f.run( 1, 60 );
	EXPECT_EQ( g.player.health.hp, 50.f );

	g.enemies[ 0 ].gun.is_aiming = false;
	f.run( 1, 60 );
	EXPECT_NEAR( g.player.health.hp, 55.f, 0.1f );

	g.player.health.hp = 0.f;
	g.player.health.hurt_timer = 5.f;    // 撃たれたすぐ後
	f.run( 1 );
	EXPECT_EQ( g.run.end, ChaseRunComponent::End::Down );
	EXPECT_TRUE( f.has_sound( f.player, "down" ) );
}

TEST( ChaseSystemsTest, 捕まるのは_見つけて追ってくる敵の手が届くときだけ )
{
	ChaseFixture f;
	f.manager.add_system< CatchSystem >( 1, & f.physics );
	auto g = f.game();
	auto& enemy = g.enemies[ 0 ];
	enemy.transform.transform.set_position( Vector( 0.f, 0.f, 1.f ) );

	f.run( 1 );
	EXPECT_TRUE( g.is_playing() ) << "気づいていない敵には捕まらない";

	enemy.alert.state = AlertState::Alarmed;
	enemy.transform.transform.set_position( Vector( 0.f, 0.f, 2.f ) );
	f.run( 1 );
	EXPECT_TRUE( g.is_playing() ) << "手が届かない";

	enemy.transform.transform.set_position( Vector( 0.f, 0.f, 1.f ) );
	auto* wall = f.add_wall( Vector( 0.f, 1.5f, 0.6f ), Vector( 5.f, 1.5f, 0.05f ) );
	f.sync();
	f.run( 1 );
	EXPECT_TRUE( g.is_playing() ) << "壁の向こう";

	f.manager.destroy_entity( f.get_id( wall ) );
	f.sync();
	enemy.perception.downed = true;
	f.run( 1 );
	EXPECT_TRUE( g.is_playing() ) << "倒れている敵には、警戒が伝わっていても捕まらない";

	enemy.perception.downed = false;
	f.run( 1 );
	EXPECT_EQ( g.run.end, ChaseRunComponent::End::Caught );
}

TEST( ChaseSystemsTest, 警報は_決めた距離より遠くの敵には届かない )
{
	// 警報は 1 回だけなので、場所ごとに作り直す
	for ( const float z : { 0.f, 6.f } )
	{
		ChaseFixture f;
		auto g = f.game();
		g.stage.alarm_radius = 5.f;
		g.enemies[ 0 ].footing.position = Vector( 0.f, 0.f, 10.f );
		chase::raise_alarm( g, "テスト", Vector( 0.f, 0.f, z ) );
		EXPECT_EQ( g.enemies[ 0 ].alert.state == AlertState::Alarmed, z > 5.f ) << "警報の場所 z = " << z;
	}
}

TEST( ChaseSystemsTest, 細い渡り道の風は_前ぶれの後に吹き_立っていると縁を越え_しゃがめば耐えられる )
{
	for ( const bool is_crouched : { false, true } )
	{
		ChaseFixture f;
		f.player->add_component< BalanceComponent >();
		f.manager.add_system< BalanceSystem >( 1, & f.time );
		auto g = f.game();
		g.stage.beams.push_back( { { -8.f, -0.25f, 8.f, 0.25f }, 0.f } );
		g.player.posture.is_crouched = is_crouched;

		float drift = 0.f;
		int warned = -1, pushed = -1;
		for ( int i = 0; i < 60 * 4; ++i )
		{
			f.run( 1 );
			if ( warned < 0 && f.has_sound( f.player, "gust" ) ) { warned = i; }
			if ( pushed < 0 && g.player.fps.push.length() > 0.f ) { pushed = i; }
			EXPECT_FLOAT_EQ( g.player.fps.push.x(), 0.f ) << "押されるのは、渡り道に直角な向きだけ";
			drift += g.player.fps.push.z() / 60.f;
		}
		ASSERT_GE( warned, 0 );
		EXPECT_GT( pushed - warned, 45 ) << "音がしてから吹くまでに、身構える間がある";
		if ( is_crouched ) { EXPECT_LT( std::abs( drift ), 0.15f ); }
		else               { EXPECT_GT( std::abs( drift ), 0.5f ); }

		g.player.transform.transform.set_position( Vector( 0.f, 0.f, 3.f ) );
		f.run( 1 );
		EXPECT_FLOAT_EQ( g.player.fps.push.length(), 0.f ) << "降りれば押されない";
	}
}

TEST( ChaseSystemsTest, 自分の足音は_走ると敵に聞こえ_歩くと聞こえない )
{
	ChaseFixture f;
	f.manager.add_system< PlayerNoiseSystem >( 1, & f.physics, & f.time );
	auto g = f.game();
	float x = 0.f;
	auto walk = [&] ( float speed, int frames ) { for ( int i = 0; i < frames; ++i ) { x += speed / 60.f; g.player.transform.transform.set_position( Vector( x, 0.f, 0.f ) ); f.run( 1 ); } };

	walk( 3.f, 60 );
	EXPECT_FALSE( g.player.perceivable.emitting_noise );
	EXPECT_TRUE( f.has_sound( f.player, "step-stone-2" ) );

	g.player.posture.stamina.is_running = true;
	walk( 5.f, 10 );
	EXPECT_TRUE( g.player.perceivable.emitting_noise );

	f.run( 1, 2 );
	EXPECT_FALSE( g.player.perceivable.emitting_noise ) << "立ち止まれば、走るキーを押していても静か";

	// 鉄板の上は、歩いても響く
	g.player.posture.stamina.is_running = false;
	g.stage.noisy_floors.push_back( { -100.f, -100.f, 100.f, 100.f } );
	walk( 3.f, 10 );
	EXPECT_TRUE( g.player.perceivable.emitting_noise );
	EXPECT_TRUE( f.has_sound( f.player, "plate" ) );
}

TEST( ChaseSystemsTest, 敵の足音は_歩いた長さで鳴る )
{
	ChaseFixture f;
	f.manager.add_system< EnemyFootstepSystem >( 1, & f.time );
	auto g = f.game();

	f.run( 1, 60 );
	g.enemies[ 0 ].entity->get_component< SoundComponent >()->requests.clear();
	for ( int i = 1; i <= 60; ++i ) { g.enemies[ 0 ].footing.position = Vector( 0.05f * i, 0.f, 0.f ); f.run( 1 ); }
	EXPECT_EQ( f.enemy->get_component< SoundComponent >()->requests.size(), 2u ) << "3m 歩けば、1.4m ごとに 2 回";
}

TEST( ChaseSystemsTest, 花火は_投げてから落ちた所で鳴る )
{
	ChaseFixture f;
	f.manager.add_system< ToolSystem >( 1, & f.physics, & f.time );
	auto g = f.game();
	auto& noise = * f.manager.find( g.stage.firework_id )->get_component< PerceivableComponent >();
	g.player.tool.selected = ChaseItem::Firework;

	g.player.input.use = true;
	f.run( 1 );
	g.player.input = {};
	EXPECT_FALSE( noise.emitting_noise ) << "まだ飛んでいる";

	f.run( 1, 30 );
	EXPECT_TRUE( noise.emitting_noise );
	EXPECT_NEAR( f.manager.find( g.stage.firework_id )->get_component< core::ecs::TransformComponent >()->transform.get_position().z(), 8.f, 0.1f );

	f.run( 1, 200 );
	EXPECT_FALSE( noise.emitting_noise ) << "3 秒で鳴り終わる";
}

TEST( ChaseSystemsTest, 盗むだけでは警報は鳴らず_仕掛けに触れると鳴って門が閉まる )
{
	ChaseFixture f;
	f.manager.add_system< InteractSystem >( 1 );
	f.manager.add_system< TrapSystem >( 2 );
	f.manager.add_system< GateSystem >( 3, & f.time );
	auto g = f.game();
	g.stage.gate_door_positions = { Vector( 20.f, 0.f, 0.f ) };
	g.stage.gate_doors = { f.get_id( f.add_wall( Vector( 20.f, -1000.f, 0.f ), Vector( 1.f, 1.f, 1.f ) ) ) };
	g.run.gate_closed = { false };
	g.stage.traps.push_back( { { 4.f, -1.f, 6.f, 1.f }, 0.2f, "赤い床" } );

	g.player.input.interact = true;
	g.player.focus.kind = FocusComponent::Kind::Item;
	f.manager.update( 1, 3 );
	g.player.input = {};
	EXPECT_TRUE( g.run.has_item );
	EXPECT_FALSE( g.run.is_alarm_raised );
	EXPECT_FALSE( g.run.gate_closed[ 0 ] );

	g.player.transform.transform.set_position( Vector( 5.f, 1.f, 0.f ) );
	f.manager.update( 1, 3 );
	EXPECT_FALSE( g.run.is_alarm_raised ) << "跳び越せば触れない";

	g.player.transform.transform.set_position( Vector( 5.f, 0.f, 0.f ) );
	f.manager.update( 1, 3 );
	EXPECT_TRUE( g.run.is_alarm_raised );
	EXPECT_TRUE( g.run.gate_closed[ 0 ] );
	EXPECT_EQ( g.enemies[ 0 ].alert.state, AlertState::Alarmed );

	for ( int i = 0; i < 500; ++i ) { f.manager.update( 1, 3 ); }
	EXPECT_FALSE( g.run.gate_closed[ 0 ] ) << "8 秒で開く";
}

TEST( ChaseSystemsTest, 終わりの演出が済むと_最初の状態に戻る )
{
	ChaseFixture f;
	f.manager.add_system< ChaseRunSystem >( 1, & f.physics, & f.time );
	auto g = f.game();
	g.stage.spawn = Vector( 3.f, 0.f, 3.f );
	g.enemies[ 0 ].pursuit.home = Vector( 0.f, 0.f, 10.f );
	g.enemies[ 0 ].transform.transform.set_position( Vector( 1.f, 0.f, 0.f ) );
	g.enemies[ 0 ].alert.state = AlertState::Alarmed;
	g.player.tool.umbrella_count = 0;
	g.run.has_item = g.run.is_alarm_raised = true;

	chase::fail_run( g );
	f.run( 1, 30 );
	EXPECT_FALSE( g.is_playing() );
	EXPECT_TRUE( g.run.has_item );

	f.run( 1, 60 );
	EXPECT_TRUE( g.is_playing() );
	EXPECT_FALSE( g.run.has_item );
	EXPECT_FALSE( g.run.is_alarm_raised );
	EXPECT_EQ( g.player.tool.umbrella_count, ToolComponent::umbrella_start );
	EXPECT_NEAR( g.player.get_position().x(), 3.f, 1e-3f );
	EXPECT_EQ( g.enemies[ 0 ].alert.state, AlertState::Unaware );
	EXPECT_NEAR( g.enemies[ 0 ].transform.transform.get_position().z(), 10.f, 1e-3f );
}

TEST( ChaseSystemsTest, 逃げ切るのは_品物を持って外へ出たときだけ )
{
	ChaseFixture f;
	f.manager.add_system< EscapeSystem >( 1 );
	auto g = f.game();
	g.player.transform.transform.set_position( Vector( 0.f, 0.f, 100.f ) );

	f.run( 1 );
	EXPECT_TRUE( g.is_playing() );

	g.run.has_item = true;
	f.run( 1 );
	EXPECT_EQ( g.run.end, ChaseRunComponent::End::Escaped );
	EXPECT_TRUE( g.run.is_quiet_escape );
	EXPECT_TRUE( f.has_sound( f.player, "clear" ) );
}

TEST( ChaseSystemsTest, 倒した敵は_しゃべりかけた言葉も追っている声も止まる )
{
	ChaseFixture f;
	f.manager.add_system< InteractSystem >( 1 );
	auto g = f.game();
	g.player.input.interact = true;
	g.player.focus.kind = FocusComponent::Kind::EnemyBack;
	g.player.focus.enemy = 0;

	f.run( 1 );
	EXPECT_TRUE( g.enemies[ 0 ].perception.downed );
	EXPECT_TRUE( f.has_sound( f.enemy, "chasing-0" ) );
}

namespace
{

/// 触れると音が鳴る物を足す
core::ecs::Entity* add_noise_prop( ChaseFixture& f, NoisePropComponent::Kind kind, const Vector& position, const Vector& fall = Vector( 0.f, 0.f, 0.f ) )
{
	auto* e = f.create( position );
	auto* prop = e->add_component< NoisePropComponent >();
	prop->kind = kind;
	prop->home = position;
	prop->fall_direction = fall;
	auto* perceivable = e->add_component< PerceivableComponent >();
	perceivable->is_hidden = true;
	perceivable->is_minor = true;
	e->add_component< SoundComponent >();
	return e;
}

Vector position_of( const core::ecs::Entity* e ) { return e->get_component< core::ecs::TransformComponent >()->transform.get_position(); }

constexpr float can_y = noise_prop::can_radius + 0.002f;

} // namespace

TEST( ChaseSystemsTest, 空き缶は_触れると転がって鳴り_やがて止まって静かになる )
{
	ChaseFixture f;
	f.manager.add_system< NoisePropSystem >( 1, & f.physics, & f.time );
	auto* can = add_noise_prop( f, NoisePropComponent::Kind::Can, Vector( 0.f, can_y, 0.35f ) );
	auto g = f.game();

	f.run( 1 );
	EXPECT_FALSE( can->get_component< NoisePropComponent >()->is_moving ) << "立ち止まっていれば、触れない";
	EXPECT_TRUE( can->get_component< PerceivableComponent >()->is_hidden );

	g.player.posture.is_moving = true;
	f.run( 1 );
	EXPECT_TRUE( ChaseFixture::has_sound( can, "can-kick" ) );
	EXPECT_TRUE( can->get_component< PerceivableComponent >()->emitting_noise );
	EXPECT_FALSE( can->get_component< PerceivableComponent >()->is_hidden );

	g.player.posture.is_moving = false;
	f.run( 1, 300 );
	EXPECT_FALSE( can->get_component< NoisePropComponent >()->is_moving );
	EXPECT_FALSE( can->get_component< PerceivableComponent >()->emitting_noise );
	EXPECT_GT( position_of( can ).z(), 1.f ) << "外へ転がる";
	EXPECT_LT( position_of( can ).z(), 5.f );
	EXPECT_NEAR( position_of( can ).y(), can_y, 0.01f ) << "床の上で止まる";
}

TEST( ChaseSystemsTest, 空き缶は_壁で跳ね返り_突き抜けない )
{
	ChaseFixture f;
	f.manager.add_system< NoisePropSystem >( 1, & f.physics, & f.time );
	f.add_wall( Vector( 0.f, 1.f, 3.f ), Vector( 3.f, 1.f, 0.05f ) );
	f.sync();
	auto* can = add_noise_prop( f, NoisePropComponent::Kind::Can, Vector( 0.f, 1.f, 1.f ) );
	auto* state = can->get_component< NoisePropComponent >();
	state->is_moving = true;
	state->velocity = Vector( 0.f, 1.f, 16.f );

	float farthest = 0.f;
	for ( int i = 0; i < 400; ++i ) { f.run( 1 ); farthest = std::max( farthest, position_of( can ).z() ); }
	EXPECT_LT( farthest, 2.95f );
	EXPECT_FALSE( state->is_moving );
	EXPECT_TRUE( ChaseFixture::has_sound( can, "can-hit" ) );
}

TEST( ChaseSystemsTest, 植木鉢は_触れると落ちて割れ_空き缶より遠くまで聞こえる )
{
	ChaseFixture f;
	f.manager.add_system< NoisePropSystem >( 1, & f.physics, & f.time );
	auto* pot = add_noise_prop( f, NoisePropComponent::Kind::Pot, Vector( 0.35f, 1.f, 0.f ), Vector( 0.f, 0.f, 1.f ) );
	auto g = f.game();
	g.player.posture.is_moving = true;

	g.player.posture.is_crouched = true;
	f.run( 1 );
	EXPECT_FALSE( pot->get_component< NoisePropComponent >()->is_moving ) << "しゃがめば、棚の下をくぐれる";

	g.player.posture.is_crouched = false;
	f.run( 1 );
	EXPECT_TRUE( pot->get_component< NoisePropComponent >()->is_moving );
	EXPECT_FALSE( pot->get_component< PerceivableComponent >()->emitting_noise ) << "落ちる間は、まだ鳴らない";

	f.run( 1, 60 );
	EXPECT_TRUE( pot->get_component< NoisePropComponent >()->is_broken );
	EXPECT_TRUE( ChaseFixture::has_sound( pot, "pot-break" ) );
	EXPECT_GT( pot->get_component< PerceivableComponent >()->noise_loudness, 1.3f );
	EXPECT_NEAR( position_of( pot ).y(), 0.f, 0.02f );
}

TEST( ChaseSystemsTest, 空き缶は_長く押すほど遠くへ飛び_右クリックでやめられる )
{
	auto throw_can = [] ( int frames, bool cancels )
	{
		ChaseFixture f;
		f.manager.add_system< CanThrowSystem >( 1, & f.physics, & f.time );
		f.manager.add_system< NoisePropSystem >( 2, & f.physics, & f.time );
		auto* can = add_noise_prop( f, NoisePropComponent::Kind::Can, Vector( 0.f, can_y, 0.f ) );
		can->get_component< NoisePropComponent >()->is_held = true;
		auto g = f.game();
		g.player.tool.held_can = ChaseFixture::get_id( can );
		g.player.tool.selected = ChaseItem::Can;

		g.player.input.use = g.player.input.use_held = true;
		f.run( 1 );
		g.player.input.use = false;
		f.run( 1, frames );
		if ( cancels ) { g.player.input.interact = true; f.run( 1 ); EXPECT_FALSE( g.player.input.interact ) << "やめる操作で、物に働きかけない"; }
		g.player.input.use_held = false;
		f.run( 1 );

		EXPECT_EQ( cancels, g.player.tool.held_can.has_value() );
		if ( cancels ) { return 0.f; }
		f.run( 2, 600 );
		EXPECT_TRUE( ChaseFixture::has_sound( can, "can-hit" ) ) << "落ちた所で鳴る";
		return position_of( can ).z();
	};

	throw_can( 30, true );
	const float tap = throw_can( 1, false ), half = throw_can( 30, false ), full = throw_can( 60, false );
	EXPECT_LT( tap, 5.f ) << "短く押すと、足元に転がる";
	EXPECT_GT( half, tap + 3.f );
	EXPECT_GT( full, half + 4.f );
	EXPECT_LT( full, 24.f );
	EXPECT_GT( full, 14.f ) << "建物の向こうまで届く";
}

TEST( ChaseSystemsTest, 敵は_空き缶の音を調べに行くが_見えているプレイヤーを優先する )
{
	ChaseFixture f;
	f.manager.add_system< PerceptionSystem >( 1, & f.physics );
	f.manager.add_system< EnemySenseSystem >( 2, & f.physics, & f.time );
	auto g = f.game();
	auto& enemy = g.enemies[ 0 ];
	auto* can = add_noise_prop( f, NoisePropComponent::Kind::Can, Vector( 3.f, can_y, 12.f ) );
	auto* noise = can->get_component< PerceivableComponent >();
	noise->is_hidden = false;
	noise->emitting_noise = true;

	// プレイヤーが見えている : 近くの空き缶より、プレイヤー
	f.run( 1 );
	ASSERT_TRUE( enemy.perception.target_visible );
	EXPECT_EQ( g.stage.player_id, enemy.perception.target_id );

	// 見えていない : 音の所を調べに行く。見つけたわけではないので、追いかける状態にはしない
	g.player.perceivable.is_hidden = true;
	f.run( 1 );
	f.run( 2 );
	EXPECT_EQ( ChaseFixture::get_id( can ), enemy.perception.target_id );
	EXPECT_EQ( AlertState::Searching, enemy.alert.state );
	EXPECT_NEAR( enemy.pursuit.known_position.x(), 3.f, 0.1f );

	// 追っている最中（見失った直後）は、気にしない
	enemy.alert.state = AlertState::Alarmed;
	enemy.pursuit.since_detected = 0.f;
	enemy.pursuit.known_position = Vector( 0.f, 0.f, 0.f );
	f.run( 1 );
	f.run( 2 );
	EXPECT_EQ( AlertState::Alarmed, enemy.alert.state );
	EXPECT_NEAR( enemy.pursuit.known_position.x(), 0.f, 0.01f );
}

TEST( ChaseSystemsTest, 花火は_数に限りがあり_やり直すと戻る )
{
	ChaseFixture f;
	f.manager.add_system< ToolSystem >( 1, & f.physics, & f.time );
	auto g = f.game();
	g.player.tool.selected = ChaseItem::Firework;

	int thrown = 0;
	for ( int i = 0; i < 5; ++i )
	{
		g.player.input.use = true;
		f.run( 1 );
		g.player.input.use = false;
		if ( g.player.tool.throw_timer > 0.f ) { ++thrown; }
		f.run( 1, 40 );
	}
	EXPECT_EQ( ToolComponent::firework_start, thrown );

	auto* can = add_noise_prop( f, NoisePropComponent::Kind::Can, Vector( 2.f, can_y, 0.f ) );
	can->get_component< core::ecs::TransformComponent >()->transform.set_position( Vector( 5.f, 3.f, 1.f ) );
	g.player.tool.held_can = ChaseFixture::get_id( can );
	chase::reset( f.physics, g );
	EXPECT_EQ( ToolComponent::firework_start, g.player.tool.firework_count );
	EXPECT_FALSE( g.player.tool.held_can.has_value() );
	EXPECT_NEAR( position_of( can ).x(), 2.f, 0.001f ) << "空き缶も最初の所へ戻る";
}

TEST( ChaseSystemsTest, 捕まると_気づかれた瞬間を見せ直してから_最初の状態に戻る )
{
	ChaseFixture f;
	f.manager.add_system< ChaseRunSystem >( 1, & f.physics, & f.time );
	auto g = f.game();
	g.stage.spawn = Vector( 3.f, 0.f, 3.f );
	g.player.transform.transform.set_position( Vector( 1.f, 0.f, 2.f ) );
	chase::record_notice( g, & g.enemies[ 0 ], "" );    // 見られた

	chase::fail_run( g );
	f.run( 1, 90 );
	EXPECT_TRUE( g.run.is_replaying );
	EXPECT_NEAR( g.run.replay_eye.z(), 10.f, 0.01f ) << "見つけた敵の目から見る";
	EXPECT_NEAR( g.run.replay_target.x(), 1.f, 0.01f );
	EXPECT_TRUE( ChaseFixture::has_sound( f.player, "found-0" ) );

	f.run( 1, 160 );
	EXPECT_FALSE( g.run.is_replaying );
	EXPECT_TRUE( g.is_playing() );
	EXPECT_FALSE( g.run.notice.is_valid );

	// 音で気づかれた : 上から見下ろす。天井があれば、その下から
	f.add_wall( Vector( 0.f, 3.f, 0.f ), Vector( 5.f, 0.1f, 5.f ) );
	f.sync();
	chase::record_notice( g, nullptr, "plate" );
	chase::fail_run( g );
	f.run( 1, 90 );
	EXPECT_TRUE( g.run.is_replaying );
	EXPECT_LT( g.run.replay_eye.y(), 2.9f );
	EXPECT_GT( g.run.replay_eye.y(), 1.5f );
	EXPECT_TRUE( ChaseFixture::has_sound( f.player, "plate" ) );
	g.player.input.use = true;
	f.run( 1 );
	EXPECT_TRUE( g.is_playing() ) << "クリックで飛ばせる";
}
