#include "pch.h"

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/SoundComponent.h>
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
	f.run( 1 );
	EXPECT_EQ( g.run.end, ChaseRunComponent::End::Caught );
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
