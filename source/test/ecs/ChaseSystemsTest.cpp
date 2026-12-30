#include "pch.h"

#include <blue_sky/ecs/system/chase/EnemyPursuitSystem.h>
#include <blue_sky/ecs/system/chase/EnemySearchSystem.h>
#include <blue_sky/ecs/system/chase/EnemyVoiceSystem.h>
#include <blue_sky/ecs/system/chase/HidingSystem.h>
#include <blue_sky/ecs/system/AlertSystem.h>
#include <blue_sky/ecs/system/chase/SwaySystem.h>
#include <blue_sky/ecs/system/chase/ReplaySystem.h>
#include <blue_sky/ecs/chase/Replay.h>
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
#include <blue_sky/ecs/system/chase/HealthTimerSystem.h>
#include <blue_sky/ecs/system/chase/InteractSystem.h>
#include <blue_sky/ecs/system/chase/PlayerNoiseSystem.h>
#include <blue_sky/ecs/system/chase/ToolSystem.h>
#include <blue_sky/ecs/system/chase/TrapSystem.h>
#include <blue_sky/ecs/component/chase/NoisePropComponent.h>
#include <blue_sky/ecs/component/chase/NoisePropSize.h>
#include <blue_sky/ecs/system/PerceptionSystem.h>
#include <blue_sky/ecs/chase/RobotLook.h>
#include <blue_sky/ecs/chase/Throwing.h>
#include <blue_sky/ecs/component/chase/BellComponent.h>
#include <blue_sky/ecs/component/chase/RideComponent.h>
#include <blue_sky/ecs/component/chase/ToolPickupComponent.h>
#include <blue_sky/ecs/system/chase/BellSystem.h>
#include <blue_sky/ecs/system/chase/ItemPoweredSystem.h>
#include <blue_sky/ecs/system/chase/ZiplineSystem.h>
#include <blue_sky/ecs/component/chase/ThrowAimComponent.h>
#include <blue_sky/ecs/component/chase/ThrownItemComponent.h>
#include <blue_sky/ecs/system/chase/FocusSystem.h>
#include <blue_sky/ecs/system/chase/ThrownItemSystem.h>
#include <blue_sky/ecs/system/chase/SentrySystem.h>
#include <blue_sky/ecs/system/chase/TrailSystem.h>
#include <blue_sky/ecs/system/chase/ThrowAimSystem.h>
#include <blue_sky/ecs/system/chase/ThrowSystem.h>
#include <blue_sky/chase/ChasePresence.h>
#include <blue_sky/chase/ChaseRun.h>
#include <blue_sky/ecs/system/chase/EnemyMotorSystem.h>
#include <blue_sky/ecs/system/chase/EnemySenseSystem.h>
#include <blue_sky/ecs/system/chase/ClimbSystem.h>
#include <blue_sky/ecs/system/chase/ToolSystem.h>
#include <blue_sky/ecs/system/chase/FallDamageSystem.h>
#include <blue_sky/ecs/system/chase/FallViewSystem.h>
#include <blue_sky/ecs/system/chase/BellViewSystem.h>
#include <blue_sky/ecs/chase/BellWave.h>
#include <blue_sky/ecs/system/chase/PlayerSpeedSystem.h>
#include <blue_sky/ecs/system/chase/PostureSystem.h>
#include <blue_sky/ecs/system/chase/NoisePropSystem.h>
#include <blue_sky/ecs/system/chase/SoundMuffleSystem.h>
#include <blue_sky/ecs/SoundRequest.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/nav/NavMesh.h>
#include <core/ecs/EntityManager.h>
#include <core/ecs/system/PhysicsSystem.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

// ---- 追いかけっこ : System を 1 つずつ動かし、コンポーネントに書かれた結果で確かめる ----

using namespace blue_sky::ecs;
using blue_sky::ai::AlertState;
namespace chase_stage = blue_sky::chase_stage;
using core::math::Vector;

namespace
{

struct FakeTime : public core::TimeManager
{
	float delta = 1.f / 60.f;
	float get_delta_time() const override { return delta; }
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
		player->add_component< ToolComponent >();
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

	/// 投げて飛ばす物を足す
	core::ecs::Entity* add_thrown( ChaseItem item )
	{
		auto* e = create( Vector( 0.f, -1000.f, 0.f ) );
		e->add_component< ThrownItemComponent >()->item = item;
		auto* perceivable = e->add_component< PerceivableComponent >();
		perceivable->is_hidden = true;
		perceivable->is_minor = item == ChaseItem::Slingshot;
		e->add_component< SoundComponent >();
		return e;
	}

	/// 左ボタンを frames 回押し続けて離す（ThrowSystem が 1 番）
	void hold( int frames )
	{
		auto g = game();
		g.player.input.use = g.player.input.use_held = true;
		run( 1 );
		g.player.input.use = false;
		run( 1, frames );
		g.player.input.use_held = false;
		run( 1 );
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

Vector position_of( const core::ecs::Entity* e ) { return e->get_component< core::ecs::TransformComponent >()->transform.get_position(); }

} // namespace

TEST( ChaseSystemsTest, ステージが無いシーンでは_何もしない )
{
	core::ecs::EntityManager manager;
	manager.add_system< CatchSystem >( 1, nullptr, nullptr );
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
	EXPECT_NEAR( g.player.health.hp, 50.f + HealthComponent::recover_rate, 0.1f );

	g.player.health.hp = 0.f;
	g.player.health.hurt_timer = 5.f;    // 撃たれたすぐ後
	f.run( 1 );
	EXPECT_EQ( g.run.end, ChaseRunComponent::End::Down );
	EXPECT_TRUE( f.has_sound( f.player, "down" ) );
}

TEST( ChaseSystemsTest, 体力は_しゃがむか隠れていると_すぐに戻る )
{
	for ( const int way : { 0, 1, 2 } )
	{
		ChaseFixture f;
		f.manager.add_system< HealthTimerSystem >( 1, & f.time );
		f.manager.add_system< HealthSystem >( 1, & f.time );
		auto g = f.game();
		g.player.health.hp = 30.f;
		g.player.health.hurt_timer = HealthComponent::hurt_time;
		g.player.posture.is_crouched = way == 1;
		if ( way == 2 ) { g.player.hiding.phase = HidingComponent::Phase::Inside; }

		f.run( 1, 54 );
		EXPECT_EQ( g.player.health.hp, 30.f ) << "けがをしたすぐ後は、戻らない";
		f.run( 1, 60 * 4 );
		if ( way == 0 ) { EXPECT_EQ( g.player.health.hp, 30.f ); }
		else            { EXPECT_EQ( g.player.health.hp, g.player.health.max ); }
	}
}

TEST( ChaseSystemsTest, 捕まるのは_見つけて追ってくる敵の手が届くときだけ )
{
	ChaseFixture f;
	f.manager.add_system< CatchSystem >( 1, & f.physics, & f.time );
	auto g = f.game();
	auto& enemy = g.enemies[ 0 ];
	enemy.transform.transform.set_position( Vector( 0.f, 0.f, 1.f ) );

	f.run( 1, 60 );
	EXPECT_TRUE( g.is_playing() ) << "気づいていない敵には捕まらない";

	enemy.alert.state = AlertState::Alarmed;
	enemy.transform.transform.set_position( Vector( 0.f, 0.f, 2.f ) );
	f.run( 1, 60 );
	EXPECT_TRUE( g.is_playing() ) << "手が届かない";

	enemy.transform.transform.set_position( Vector( 0.f, 0.f, 1.f ) );
	auto* wall = f.add_wall( Vector( 0.f, 1.5f, 0.6f ), Vector( 5.f, 1.5f, 0.05f ) );
	f.sync();
	f.run( 1, 60 );
	EXPECT_TRUE( g.is_playing() ) << "壁の向こう";

	f.manager.destroy_entity( f.get_id( wall ) );
	f.sync();
	enemy.perception.downed = true;
	f.run( 1, 60 );
	EXPECT_TRUE( g.is_playing() ) << "倒れている敵には、警戒が伝わっていても捕まらない";

	enemy.perception.downed = false;
	f.run( 1, 60 );
	EXPECT_EQ( g.run.end, ChaseRunComponent::End::Caught );
}

TEST( ChaseSystemsTest, 手が届いてから捕まるまでに_腕を伸ばす音が鳴り_離れれば捕まらない )
{
	ChaseFixture f;
	f.manager.add_system< CatchSystem >( 1, & f.physics, & f.time );
	auto g = f.game();
	auto& enemy = g.enemies[ 0 ];
	enemy.alert.state = AlertState::Alarmed;
	enemy.transform.transform.set_position( Vector( 0.f, 0.f, -1.f ) );    // 後ろ
	f.run( 1, 20 );
	EXPECT_TRUE( g.is_playing() );
	EXPECT_TRUE( f.has_sound( f.enemy, "reach-0" ) );

	enemy.transform.transform.set_position( Vector( 0.f, 0.f, -2.f ) );
	f.run( 1 );
	enemy.transform.transform.set_position( Vector( 0.f, 0.f, -1.f ) );
	f.run( 1, 20 );
	EXPECT_TRUE( g.is_playing() ) << "離れたら、はじめから";
	f.run( 1, 30 );
	EXPECT_EQ( g.run.end, ChaseRunComponent::End::Caught );
}

TEST( ChaseSystemsTest, 近くの敵は体のうなりで分かり_近いほど大きく_倒すと静かになる )
{
	ChaseFixture f;
	f.manager.add_system< EnemyMotorSystem >( 1 );
	auto g = f.game();
	auto& enemy = g.enemies[ 0 ];
	auto& requests = f.enemy->get_component< SoundComponent >()->requests;
	auto volume_at = [&] ( float distance )
	{
		requests.clear();
		enemy.footing.position = Vector( 0.f, 0.f, - distance );
		f.run( 1 );
		return requests.empty() || ! requests.back().volume ? 0.f : * requests.back().volume;
	};
	EXPECT_EQ( volume_at( 20.f ), 0.f );
	EXPECT_GT( volume_at( 8.f ), 0.f );
	EXPECT_GT( volume_at( 3.f ), volume_at( 8.f ) * 2.f );

	enemy.perception.downed = true;
	requests.clear();
	f.run( 1 );
	ASSERT_EQ( requests.size(), 1u );
	EXPECT_EQ( requests[ 0 ].action, SoundComponent::Action::STOP );

	namespace presence = blue_sky::chase_presence;
	EXPECT_GT( presence::get_step_volume( 4.f ), presence::get_step_volume( 15.f ) * 2.f ) << "足音も、近づくとはっきり大きくなる";
}

TEST( ChaseSystemsTest, スイッチを切られた敵は_時間がたっても警報が鳴っても起きない )
{
	ChaseFixture f;
	f.manager.add_system< EnemySenseSystem >( 1, & f.physics, & f.time );
	auto g = f.game();
	auto& enemy = g.enemies[ 0 ];
	chase::neutralize( enemy );
	f.run( 1, 60 * 40 );
	EXPECT_TRUE( enemy.perception.downed );
	chase::raise_alarm( g, "テスト", Vector( 0.f, 0.f, 0.f ) );
	f.run( 1, 60 );
	EXPECT_TRUE( enemy.perception.downed );
	EXPECT_NE( enemy.alert.state, AlertState::Alarmed );

	chase::reset( f.physics, g );
	EXPECT_FALSE( enemy.perception.downed ) << "やり直すと、元に戻る";
}

TEST( ChaseSystemsTest, けがをすると走れず遅くなり_深手ならしゃがみ歩きより遅い )
{
	ChaseFixture f;
	f.manager.add_system< PostureSystem >( 1, & f.physics, & f.time );
	f.manager.add_system< PlayerSpeedSystem >( 2 );
	auto g = f.game();
	g.player.input.run = g.player.input.forward = true;
	g.player.posture.is_moving = true;
	auto speed_at = [&] ( float hp ) { g.player.health.hp = hp; f.run( 1 ); f.run( 2 ); return g.player.fps.move_speed; };

	EXPECT_FLOAT_EQ( speed_at( 100.f ), blue_sky::chase_run::walk_speed );
	EXPECT_TRUE( g.player.fps.is_sprinting );
	EXPECT_FLOAT_EQ( speed_at( 80.f ), blue_sky::chase_run::hurt_speed );
	EXPECT_FALSE( g.player.fps.is_sprinting );
	EXPECT_FLOAT_EQ( speed_at( 40.f ), blue_sky::chase_run::deep_speed );
	EXPECT_FALSE( g.player.fps.is_sprinting );
}

TEST( ChaseSystemsTest, 高い所から落ちると_高さに応じて_けが_深手_倒れる )
{
	using Wound = HealthComponent::Wound;
	auto fall = [] ( float height )
	{
		ChaseFixture f;
		f.manager.add_system< FallDamageSystem >( 1, & f.time );
		auto g = f.game();
		g.player.fps.landing_impact = std::sqrt( 2.f * 9.8f * height );
		f.run( 1 );
		EXPECT_EQ( g.player.health.hurt_timer > 0.f, height > 3.3f ) << height;
		return std::pair( g.player.health.get_wound(), g.is_playing() );
	};
	EXPECT_EQ( fall( 3.2f ), std::pair( Wound::None, true ) ) << "1 階ぶんは無傷";
	EXPECT_EQ( fall( 6.4f ), std::pair( Wound::Hurt, true ) );
	EXPECT_EQ( fall( 9.6f ), std::pair( Wound::Deep, true ) );
	EXPECT_EQ( fall( 12.8f ), std::pair( Wound::Deep, true ) );
	EXPECT_FALSE( fall( 16.f ).second ) << "5 階から落ちると助からない";
}

TEST( ChaseSystemsTest, 敵から見える距離は_動くとすぐ伸び_止まると少しずつ縮む )
{
	ChaseFixture f;
	f.manager.add_system< PostureSystem >( 1, & f.physics, & f.time );
	auto g = f.game();
	auto& visibility = g.player.perceivable.visibility;

	g.player.posture.is_moving = true;
	f.run( 1 );
	EXPECT_FLOAT_EQ( visibility, blue_sky::chase_run::stand_walk.range );
	g.player.input.run = g.player.input.forward = true;
	f.run( 1, 2 );
	EXPECT_FLOAT_EQ( visibility, blue_sky::chase_run::stand_run.range );

	g.player.input.run = g.player.input.forward = g.player.posture.is_moving = false;
	f.run( 1 );
	EXPECT_GT( visibility, blue_sky::chase_run::stand_walk.range );
	f.run( 1, 60 );
	EXPECT_FLOAT_EQ( visibility, blue_sky::chase_run::stand_still.range );

	g.enemies[ 0 ].alert.state = AlertState::Alarmed;
	f.run( 1 );
	EXPECT_FLOAT_EQ( visibility, 1.f ) << "追われている間は、止まっても見失ってもらえない";
}

TEST( ChaseSystemsTest, パチンコの石は_引く強さによらず_画面の真ん中に見えている所へ当たる )
{
	ChaseFixture f;
	f.add_wall( Vector( 0.f, 3.f, 14.f ), Vector( 20.f, 3.f, 0.5f ) );
	f.sync();
	auto g = f.game();
	g.player.fps.yaw = 0.25f;
	g.player.fps.pitch = -0.06f;
	const Vector eye = g.player.get_eye();
	const Vector direction( std::sin( 0.25f ) * std::cos( 0.06f ), std::sin( 0.06f ), std::cos( 0.25f ) * std::cos( 0.06f ) );
	const Vector aim = eye + direction * ( ( 13.5f - eye.z() ) / direction.z() );
	for ( const float charge : { 0.f, 0.5f, 1.f } )
	{
		const auto launch = throwing::get_launch( f.physics, g.player, ChaseItem::Slingshot, charge );
		const Vector hit = launch.at( ( 13.5f - launch.at( 0.f ).z() ) / ( launch.at( 1.f ).z() - launch.at( 0.f ).z() ) );
		EXPECT_LT( ( hit - aim ).length(), 0.08f ) << charge;
	}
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

TEST( ChaseSystemsTest, 細い渡り道の風は_前ぶれの後に吹き_しゃがめばぎりぎり残り_歩くと落ち_走るともっと流される )
{
	constexpr float half_width = 0.15f;
	float drifts[ 3 ] = {};
	for ( const int step : { 0, 1, 2 } )    // しゃがむ・歩く・走る
	{
		ChaseFixture f;
		f.player->add_component< BalanceComponent >();
		f.manager.add_system< BalanceSystem >( 1, & f.time );
		auto g = f.game();
		g.stage.beams.push_back( { { -8.f, - half_width, 8.f, half_width }, 0.f } );
		g.player.posture.is_crouched = step == 0;
		g.player.posture.is_moving = true;
		g.player.posture.stamina.is_running = step == 2;

		float z = 0.f;
		int warned = -1, pushed = -1;
		const int frames = step == 0 ? 60 * 60 : 60 * 4;    // しゃがむ方は、1 分のあいだ何度吹かれても落ちないこと
		for ( int i = 0; i < frames; ++i )
		{
			f.run( 1 );
			if ( warned < 0 && f.has_sound( f.player, "gust" ) ) { warned = i; }
			if ( pushed < 0 && g.player.fps.push.length() > 0.2f * ( step == 0 ? 0.2f : 1.f ) ) { pushed = i; }
			EXPECT_FLOAT_EQ( g.player.fps.push.x(), 0.f ) << "押されるのは、渡り道に直角な向きだけ";
			z += g.player.fps.push.z() / 60.f;
			drifts[ step ] = std::max( drifts[ step ], std::abs( z ) );
			if ( step == 0 ) { g.player.transform.transform.set_position( Vector( 0.f, 0.f, z ) ); }
		}
		ASSERT_GE( warned, 0 );
		EXPECT_GT( pushed - warned, 45 ) << "音がしてから吹くまでに、身構える間がある";

		g.player.transform.transform.set_position( Vector( 0.f, 0.f, 3.f ) );
		f.run( 1 );
		EXPECT_FLOAT_EQ( g.player.fps.push.length(), 0.f ) << "降りれば押されない";
	}
	EXPECT_LT( drifts[ 0 ], half_width );
	EXPECT_GT( drifts[ 0 ], half_width * 0.6f ) << "しゃがんでも、縁の近くまで流される";
	EXPECT_GT( drifts[ 1 ], half_width * 3.f );
	EXPECT_GT( drifts[ 2 ], drifts[ 1 ] * 1.5f );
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
	EXPECT_TRUE( f.has_sound( f.player, "step-stone-walk-2" ) );

	g.player.posture.stamina.is_running = true;
	walk( 5.f, 60 );
	EXPECT_TRUE( g.player.perceivable.emitting_noise );

	f.run( 1, 2 );
	EXPECT_FALSE( g.player.perceivable.emitting_noise ) << "立ち止まれば、走るキーを押していても静か";

	EXPECT_TRUE( f.has_sound( f.player, "step-stone-run-1" ) || f.has_sound( f.player, "step-stone-run-2" ) );

	// トタンの上は、歩いても響く。しゃがめば、近くにしか聞こえない
	g.player.posture.stamina.is_running = false;
	g.stage.noisy_floors.push_back( { -100.f, -100.f, 100.f, 100.f } );
	walk( 3.f, 60 );
	EXPECT_TRUE( g.player.perceivable.emitting_noise );
	EXPECT_NEAR( g.player.perceivable.noise_loudness, 0.75f, 0.001f );
	EXPECT_TRUE( f.has_sound( f.player, "step-tin-walk-1" ) );
	g.player.posture.is_crouched = true;
	walk( 1.f, 130 );
	EXPECT_LT( g.player.perceivable.noise_loudness, 0.4f );
	EXPECT_TRUE( f.has_sound( f.player, "step-tin-soft-1" ) );
}

TEST( ChaseSystemsTest, 床の素材は_場所と高さで決まり_響く素材ほど遠くまで聞こえる )
{
	using floor_kind::Floor;
	using floor_kind::Step;
	ChaseStageComponent stage;
	const chase_stage::Rect r = { -1.f, -1.f, 1.f, 1.f };
	EXPECT_EQ( floor_kind::get_floor( stage, Vector( 0.f, 0.f, 0.f ) ), Floor::Stone );
	EXPECT_EQ( floor_kind::get_floor( stage, Vector( 0.f, 3.2f, 0.f ) ), Floor::Concrete );
	stage.stairs = { r };
	EXPECT_EQ( floor_kind::get_floor( stage, Vector( 0.f, 1.f, 0.f ) ), Floor::Iron );
	EXPECT_EQ( floor_kind::get_floor( stage, Vector( 0.f, 0.f, 0.f ) ), Floor::Stone ) << "階段の下の地面";
	stage.noisy_floors = { r };
	EXPECT_EQ( floor_kind::get_floor( stage, Vector( 0.f, 0.f, 0.f ) ), Floor::Tin );
	stage.iron_floors = { { r, 9.6f } };
	EXPECT_EQ( floor_kind::get_floor( stage, Vector( 0.f, 9.6f, 0.f ) ), Floor::Iron );
	stage.beams = { { r, 16.f } };
	EXPECT_EQ( floor_kind::get_floor( stage, Vector( 0.f, 16.f, 0.f ) ), Floor::Wood );

	for ( const auto floor : floor_kind::all )
	{
		EXPECT_LE( floor_kind::get_noise_radius( floor, Step::Sneak ), floor_kind::get_noise_radius( floor, Step::Walk ) );
		EXPECT_LT( floor_kind::get_noise_radius( floor, Step::Walk ), floor_kind::get_noise_radius( floor, Step::Run ) );
		EXPECT_LE( floor_kind::get_noise_radius( floor, Step::Sneak ), 3.f ) << "しゃがめば、どの床でも近くにしか聞こえない";
	}
}

TEST( ChaseSystemsTest, 敵の足音は_歩いた長さで鳴り_床の素材で変わる )
{
	ChaseFixture f;
	f.manager.add_system< EnemyFootstepSystem >( 1, & f.time );
	auto g = f.game();

	f.run( 1, 60 );
	g.enemies[ 0 ].entity->get_component< SoundComponent >()->requests.clear();
	for ( int i = 1; i <= 60; ++i ) { g.enemies[ 0 ].footing.position = Vector( 0.05f * i, 0.f, 0.f ); f.run( 1 ); }
	EXPECT_EQ( f.enemy->get_component< SoundComponent >()->requests.size(), 2u ) << "3m 歩けば、1.4m ごとに 2 回";
	EXPECT_TRUE( f.has_sound( f.enemy, "step-stone-1-0" ) );

	g.stage.stairs.push_back( { -100.f, -100.f, 100.f, 100.f } );
	for ( int i = 1; i <= 60; ++i ) { g.enemies[ 0 ].footing.position = Vector( 3.f + 0.05f * i, 1.f, 0.f ); f.run( 1 ); }
	EXPECT_TRUE( f.has_sound( f.enemy, "step-iron-1-0" ) );
}

TEST( ChaseSystemsTest, 花火は_狙った向きへ_押した長さだけ飛び_落ちた所から走り回って鳴る )
{
	auto land = [] ( int frames, float yaw )
	{
		ChaseFixture f;
		f.manager.add_system< ThrowSystem >( 1, & f.physics, & f.time );
		f.manager.add_system< ThrownItemSystem >( 2, & f.physics, & f.time );
		auto* firework = f.add_thrown( ChaseItem::Firework );
		auto g = f.game();
		g.player.tool.selected = ChaseItem::Firework;
		g.player.fps.yaw = yaw;
		f.hold( frames );
		auto& state = * firework->get_component< ThrownItemComponent >();
		auto& noise = * firework->get_component< PerceivableComponent >();
		EXPECT_EQ( g.player.tool.firework_count, ToolComponent::firework_start - 1 );
		f.run( 2 );
		EXPECT_FALSE( noise.emitting_noise ) << "まだ飛んでいる";
		for ( int i = 0; i < 300 && state.phase == ThrownItemComponent::Phase::Flying; ++i ) { f.run( 2 ); }
		const Vector p = position_of( firework );
		f.run( 2 );
		EXPECT_TRUE( noise.emitting_noise );
		EXPECT_GT( noise.noise_loudness, 2.f );
		EXPECT_TRUE( ChaseFixture::has_sound( firework, "firework" ) );
		f.run( 2, 60 );
		const Vector q = position_of( firework );
		EXPECT_GT( ( q - p ).length(), 0.05f ) << "じっとしていない";
		EXPECT_LT( ( q - p ).length(), 3.f );
		EXPECT_NEAR( q.y(), 0.f, 0.1f );
		f.run( 2, 150 );
		EXPECT_FALSE( noise.emitting_noise ) << "3 秒で鳴り終わる";
		EXPECT_EQ( state.phase, ThrownItemComponent::Phase::Rest );
		return p;
	};
	const Vector tap = land( 1, 0.f ), full = land( 60, 0.f ), side = land( 60, 1.5708f );
	EXPECT_LT( tap.z(), 4.f );
	EXPECT_GT( full.z(), tap.z() + 6.f );
	EXPECT_GT( side.x(), 6.f );
	EXPECT_NEAR( side.z(), 0.f, 0.6f );
}

TEST( ChaseSystemsTest, 煙玉は_落ちた床の上に煙が立ち_5秒で消える )
{
	ChaseFixture f;
	f.manager.add_system< ThrowSystem >( 1, & f.physics, & f.time );
	f.manager.add_system< ThrownItemSystem >( 2, & f.physics, & f.time );
	f.add_thrown( ChaseItem::Smoke );
	f.add_wall( Vector( 0.f, 1.f, 8.f ), Vector( 4.f, 1.f, 5.f ) );    // 高さ 2m の台
	f.sync();
	auto g = f.game();
	auto* smoke = chase::find_transform( g, g.stage.smoke_id );
	g.player.tool.selected = ChaseItem::Smoke;
	g.player.fps.pitch = -0.6f;
	f.hold( 45 );
	f.run( 2, 120 );
	EXPECT_NEAR( smoke->transform.get_position().y(), 2.f + 1.2f, 0.2f ) << "台の上に落ちたら、台の上";
	EXPECT_GT( g.player.tool.smoke_timer, 3.f );
	f.run( 2, 300 );
	EXPECT_LT( smoke->transform.get_position().y(), -100.f );
}

TEST( ChaseSystemsTest, やり直すと_前の回の煙は残らない )
{
	ChaseFixture f;
	auto g = f.game();
	auto* smoke = chase::find_transform( g, g.stage.smoke_id );
	smoke->transform.set_position( Vector( 0.f, 1.2f, 5.f ) );
	g.player.tool.smoke_timer = 4.f;

	chase::reset( f.physics, g );

	EXPECT_EQ( g.player.tool.smoke_timer, 0.f );
	EXPECT_LT( smoke->transform.get_position().y(), -100.f ) << "煙の球が残ると、見えない壁として視線を遮り続ける";
}

TEST( ChaseSystemsTest, 投げる操作は_どの道具も同じで_見えた飛ぶ道のとおりに飛ぶ )
{
	for ( const auto item : { ChaseItem::Firework, ChaseItem::Smoke, ChaseItem::Slingshot } )
	{
		ChaseFixture f;
		f.manager.add_system< ThrowSystem >( 1, & f.physics, & f.time );
		f.manager.add_system< ThrownItemSystem >( 2, & f.physics, & f.time );
		auto* e = f.add_thrown( item );
		auto g = f.game();
		g.enemies[ 0 ].transform.transform.set_position( Vector( 30.f, 0.f, 30.f ) );
		g.player.tool.selected = item;
		g.player.tool.stone_count = 3;
		g.player.fps.pitch = -0.3f;

		g.player.input.use = g.player.input.use_held = true;
		f.run( 1 );
		g.player.input.use = false;
		f.run( 1, 30 );
		EXPECT_TRUE( g.player.tool.is_charging );
		EXPECT_NEAR( g.player.tool.charge, 0.5f, 0.02f );
		const auto launch = throwing::get_launch( f.physics, g.player, item, g.player.tool.charge );
		g.player.input.use_held = false;
		f.run( 1 );
		EXPECT_FALSE( g.player.tool.is_charging );
		for ( int i = 1; i <= 30; ++i )
		{
			f.run( 2 );
			EXPECT_LT( ( position_of( e ) - launch.at( i / 60.f ) ).length(), 0.12f ) << static_cast< int >( item ) << " : " << i;
		}
	}
}

TEST( ChaseSystemsTest, すぐ離したときは_長く押した場合の道を見せ_一度長く押したら見せない )
{
	ChaseFixture f;
	f.manager.add_system< ThrowSystem >( 1, & f.physics, & f.time );
	f.manager.add_system< ThrownItemSystem >( 2, & f.physics, & f.time );
	for ( int i = 0; i < 4; ++i ) { f.add_thrown( ChaseItem::Smoke ); }
	auto g = f.game();
	g.player.tool.selected = ChaseItem::Smoke;
	g.player.tool.smoke_count = 4;

	f.hold( 1 );
	EXPECT_GT( g.player.tool.hint_timer, 1.f );
	EXPECT_EQ( g.player.tool.hint_item, ChaseItem::Smoke );
	f.run( 1, 90 );
	EXPECT_FLOAT_EQ( g.player.tool.hint_timer, 0.f );

	f.hold( 45 );
	EXPECT_TRUE( g.player.tool.has_held );
	f.hold( 1 );
	EXPECT_FLOAT_EQ( g.player.tool.hint_timer, 0.f );
	EXPECT_EQ( g.player.tool.smoke_count, 1 );
}

TEST( ChaseSystemsTest, パチンコは_遠くから背中のスイッチを押して止め_正面から当てると気づかれる )
{
	for ( const bool is_back : { true, false } )
	{
		ChaseFixture f;
		f.manager.add_system< ThrowSystem >( 1, & f.physics, & f.time );
		f.manager.add_system< ThrownItemSystem >( 2, & f.physics, & f.time );
		auto* stone = f.add_thrown( ChaseItem::Slingshot );
		auto g = f.game();
		auto& enemy = g.enemies[ 0 ];
		enemy.transform.transform.set_position( Vector( 0.f, 0.f, 25.f ) );
		if ( is_back )
		{
			core::math::Quaternion away;
			away.set_yaw_pitch_roll( 0.f, 0.f, 0.f );
			enemy.transform.transform.set_rotation( away );
		}
		g.player.tool.selected = ChaseItem::Slingshot;
		g.player.tool.stone_count = 1;
		g.player.fps.pitch = std::atan2( 1.5f - 0.92f, 25.f );    // 見えている所へ、まっすぐ飛ぶ
		f.hold( 60 );
		f.run( 2, 90 );

		EXPECT_EQ( enemy.perception.downed, is_back );
		EXPECT_EQ( ChaseFixture::has_sound( stone, is_back ? "switch" : "robot-clang" ), true );
		if ( ! is_back )
		{
			EXPECT_EQ( enemy.alert.state, AlertState::Searching );
			EXPECT_NEAR( enemy.pursuit.known_position.z(), 0.f, 0.1f ) << "撃った人のいた方を調べに来る";
		}
		EXPECT_EQ( g.player.tool.stone_count, 0 );
	}
}

TEST( ChaseSystemsTest, 狙いの印がスイッチに付いていれば_距離や向きによらず必ず押せる )
{
	int locked = 0;
	for ( const float fps : { 30.f, 60.f, 144.f } )
	{
		for ( float distance = 5.f; distance < 40.f; distance += 5.3f )
		{
			for ( const auto& [ shift, turn ] : std::initializer_list< std::pair< float, float > >{ { 0.f, 0.f }, { -0.25f, 0.f }, { 0.28f, 0.f }, { 0.f, 0.7f }, { 0.2f, 0.7f }, { 0.1f, -1.1f }, { -0.1f, -1.1f }, { 0.2f, 1.3f }, { 0.3f, 1.3f }, { -0.2f, -1.3f } } )
			{
				ChaseFixture f;
				f.time.delta = 1.f / fps;
				f.manager.add_system< ThrowSystem >( 1, & f.physics, & f.time );
				f.manager.add_system< ThrowAimSystem >( 2, & f.physics, & f.time );
				f.manager.add_system< ThrownItemSystem >( 3, & f.physics, & f.time );
				f.add_thrown( ChaseItem::Slingshot );
				f.player->add_component< ThrowAimComponent >();
				auto g = f.game();
				auto& enemy = g.enemies[ 0 ];
				enemy.transform.transform.set_position( Vector( shift, 0.f, distance ) );
				core::math::Quaternion away;
				away.set_yaw_pitch_roll( turn, 0.f, 0.f );
				enemy.transform.transform.set_rotation( away );
				g.player.tool.selected = ChaseItem::Slingshot;
				g.player.tool.stone_count = 1;
				g.player.fps.pitch = std::atan2( 1.5f - 0.92f, distance );
				for ( int i = 0; i < static_cast< int >( fps ) * 2; ++i ) { g.player.tool.charge = 1.f; f.run( 2 ); }
				if ( ! f.player->get_component< ThrowAimComponent >()->target ) { continue; }

				++locked;
				f.hold( static_cast< int >( fps ) * 2 );
				f.run( 3, static_cast< int >( fps ) * 2 );
				EXPECT_TRUE( enemy.perception.downed ) << "距離 " << distance << "・ずれ " << shift << "・向き " << turn << "・1 秒 " << fps << " コマ";
			}
		}
	}
	EXPECT_GT( locked, 50 );
}

TEST( ChaseSystemsTest, 石は_拾うと3つ増えて_やり直すと戻る )
{
	ChaseFixture f;
	f.manager.add_system< FocusSystem >( 1 );
	f.manager.add_system< InteractSystem >( 2 );
	auto* stone = f.create( Vector( 0.f, 0.05f, 1.2f ) );
	stone->add_component< ToolPickupComponent >()->home = Vector( 0.f, 0.05f, 1.2f );
	auto g = f.game();
	g.stage.item_position = Vector( 50.f, 0.f, 0.f );
	g.stage.pickups.push_back( ChaseFixture::get_id( stone ) );
	g.player.fps.pitch = 0.85f;

	f.run( 1 );
	ASSERT_EQ( g.player.focus.kind, FocusComponent::Kind::Pickup );
	g.player.input.interact = true;
	f.run( 2 );
	g.player.input.interact = false;
	EXPECT_EQ( g.player.tool.stone_count, 3 );
	EXPECT_EQ( g.player.tool.selected, ChaseItem::Slingshot );
	f.run( 1 );
	EXPECT_EQ( g.player.focus.kind, FocusComponent::Kind::None ) << "拾った石は、もう無い";

	chase::reset( f.physics, g );
	EXPECT_EQ( g.player.tool.stone_count, 0 );
	EXPECT_NEAR( position_of( stone ).z(), 1.2f, 0.001f );
}

TEST( ChaseSystemsTest, 落ちている道具は_拾うと増えて手に持ち_上限なら拾えない )
{
	for ( const auto item : { ChaseItem::Firework, ChaseItem::Smoke, ChaseItem::Umbrella } )
	{
		ChaseFixture f;
		f.manager.add_system< FocusSystem >( 1 );
		f.manager.add_system< InteractSystem >( 2 );
		auto* e = f.create( Vector( 0.f, 0.05f, 1.2f ) );
		auto* pickup = e->add_component< ToolPickupComponent >();
		pickup->home = Vector( 0.f, 0.05f, 1.2f );
		pickup->item = item;
		pickup->count = 1;
		auto g = f.game();
		g.stage.item_position = Vector( 50.f, 0.f, 0.f );
		g.stage.pickups.push_back( ChaseFixture::get_id( e ) );
		g.player.fps.pitch = 0.85f;
		int& count = * g.player.tool.find_count( item );
		const int start = count;

		count = ToolComponent::get_max( item );
		f.run( 1 );
		EXPECT_EQ( g.player.focus.kind, FocusComponent::Kind::None ) << "もう持てない";

		count = start;
		f.run( 1 );
		ASSERT_EQ( g.player.focus.kind, FocusComponent::Kind::Pickup );
		g.player.input.interact = true;
		f.run( 2 );
		EXPECT_EQ( count, start + 1 );
		EXPECT_EQ( g.player.tool.selected, item );
		chase::reset( f.physics, g );
		EXPECT_EQ( count, start );
		EXPECT_FALSE( pickup->is_taken );
	}
}

TEST( ChaseSystemsTest, 傘は_空中で押すと着地まで開いたままで_もう一度押すと閉じる )
{
	ChaseFixture f;
	f.manager.add_system< ToolSystem >( 1, & f.time );
	auto g = f.game();
	auto& player = g.player;
	player.tool.selected = ChaseItem::Umbrella;
	auto press = [&] { player.input.use = player.input.use_held = true; f.run( 1 ); player.input.use = false; f.run( 1, 5 ); player.input.use_held = false; f.run( 1 ); };

	press();
	EXPECT_FALSE( player.fps.umbrella_open ) << "地上では開かない";

	player.fps.is_grounded = false;
	press();
	f.run( 1, 60 );
	EXPECT_TRUE( player.fps.umbrella_open ) << "離しても開いている";
	EXPECT_FLOAT_EQ( player.tool.umbrella_spread, 1.f );
	EXPECT_EQ( player.tool.umbrella_count, ToolComponent::umbrella_start - 1 );

	press();
	EXPECT_FALSE( player.fps.umbrella_open ) << "押し続けていても、また開きはしない";
	EXPECT_TRUE( f.has_sound( f.player, "umbrella-close" ) );
	EXPECT_EQ( player.tool.umbrella_count, ToolComponent::umbrella_start - 1 );
	f.run( 1, 30 );
	EXPECT_FLOAT_EQ( player.tool.umbrella_spread, 0.f );

	press();
	EXPECT_TRUE( player.fps.umbrella_open );
	player.fps.is_grounded = true;
	f.run( 1 );
	EXPECT_FALSE( player.fps.umbrella_open );
	player.input.use_held = true;    // 押したまま、縁から踏み出す
	f.run( 1 );
	player.fps.is_grounded = false;
	f.run( 1 );
	EXPECT_TRUE( player.fps.umbrella_open );
}

TEST( ChaseSystemsTest, パチンコは_狙い続けると手がぶれ_最後は狙い直しになる )
{
	ChaseFixture f;
	f.manager.add_system< ThrowSystem >( 1, & f.physics, & f.time );
	f.add_thrown( ChaseItem::Slingshot );
	auto g = f.game();
	auto& player = g.player;
	player.tool.selected = ChaseItem::Slingshot;
	player.tool.stone_count = 3;
	player.fps.yaw = 0.f;
	auto get_shake = [&] ( int frames ) { float most = 0.f; for ( int i = 0; i < frames; ++i ) { f.run( 1 ); most = ( std::max )( most, std::abs( player.fps.yaw ) ); } return most; };

	player.input.use = player.input.use_held = true;
	f.run( 1 );
	player.input.use = false;
	EXPECT_FLOAT_EQ( get_shake( 110 ), 0.f ) << "引き切ってから 1 秒ほどは、ぶれない";
	const float early = get_shake( 60 ), late = get_shake( 110 );
	EXPECT_GT( early, 0.f );
	EXPECT_GT( late, early * 3.f ) << "だんだん大きくぶれる";
	EXPECT_LT( late, 0.04f );
	EXPECT_TRUE( player.tool.is_charging );

	f.run( 1, 40 );
	EXPECT_FALSE( player.tool.is_charging ) << "構えが解け、押し続けていても引き直さない";
	EXPECT_EQ( player.tool.stone_count, 3 ) << "石は減らない";
	player.input.use_held = false;
	f.run( 1, 150 );
	EXPECT_FLOAT_EQ( player.tool.arm_strain, 0.f );
}

TEST( ChaseSystemsTest, 落ちる速さは_コマ数が変わっても現実と同じ )
{
	for ( const float dt : { 1.f / 120.f, 1.f / 60.f, 1.f / 30.f, 1.f / 15.f } )
	{
		core::physics::PhysicsManager physics;
		FakeTime time;
		time.delta = dt;
		core::ecs::EntityManager manager;
		manager.add_system< core::ecs::PhysicsSystem >( 0, & physics, & time );
		auto* e = manager.create_entity();
		auto* transform = e->add_component< core::ecs::TransformComponent >();
		transform->transform.set_identity();
		transform->transform.set_position( Vector( 0.f, 100.f, 0.f ) );
		e->add_component< core::ecs::RigidBodyComponent >()->mass = 70.f;
		manager.update( 0, 0 );    // 剛体を作る
		for ( float t = 0.f; t < 2.f - dt * 0.5f; t += dt ) { manager.update( 0, 0 ); }
		EXPECT_NEAR( 100.f - transform->transform.get_position().y(), 19.6f, 0.6f ) << "2 秒で 19.6m（1 コマ " << dt << " 秒）";
	}
}

TEST( ChaseSystemsTest, 見つけた相手が物陰に入っても_しばらくは赤いまま追う )
{
	ChaseFixture f;
	f.manager.add_system< AlertSystem >( 1, & f.time );
	f.manager.add_system< EnemyPursuitSystem >( 1, & f.physics, & f.time );
	auto g = f.game();
	auto& enemy = g.enemies[ 0 ];
	auto start = [&] ( bool has_sensed )
	{
		enemy.alert.state = AlertState::Alarmed;
		enemy.alert.awareness = 1.f;
		enemy.footing.position = Vector( 0.f, 0.f, 10.f );    // まだ着いていない
		enemy.pursuit.has_sensed = has_sensed;
		enemy.pursuit.since_detected = 0.f;
		enemy.pursuit.stall_time = 0.f;
		enemy.pursuit.known_position = enemy.perception.last_seen_position = Vector( 0.f, 0.f, 0.f );
	};
	// 見えないまま seconds 秒たつ。進み続けていることにする
	auto pass = [&] ( float seconds )
	{
		for ( float t = 0.f; t < seconds; t += 1.f / 60.f ) { enemy.pursuit.since_detected += 1.f / 60.f; enemy.pursuit.stall_time = 0.f; f.run( 1 ); }
	};

	start( true );
	pass( PursuitComponent::chase_memory - 0.5f );
	EXPECT_EQ( AlertState::Alarmed, enemy.alert.state );
	pass( 1.2f );
	EXPECT_EQ( AlertState::Searching, enemy.alert.state ) << "いつまでもは追わない";

	// 警報で知らされただけの敵は、すぐに用心して探す動きになる
	start( false );
	pass( 2.f );
	EXPECT_EQ( AlertState::Searching, enemy.alert.state );
}

TEST( ChaseSystemsTest, つかむときは_体がめり込まない所で足を止める )
{
	ChaseFixture f;
	f.manager.add_system< EnemyPursuitSystem >( 1, & f.physics, & f.time );
	auto g = f.game();
	auto& enemy = g.enemies[ 0 ];
	enemy.alert.state = AlertState::Alarmed;
	enemy.pursuit.has_sensed = true;
	enemy.pursuit.since_detected = 0.f;
	enemy.pursuit.known_position = Vector( 0.f, 0.f, 0.f );
	for ( const float distance : { 1.2f, 0.8f } )
	{
		enemy.footing.position = Vector( 0.f, 0.f, distance );
		enemy.transform.transform.set_position( enemy.footing.position );
		enemy.pursuit.reach_timer = 0.1f;
		f.run( 1 );
		EXPECT_EQ( distance > PursuitComponent::stand_off, enemy.patrol.move_speed > 0.f );
	}
	EXPECT_NEAR( enemy.transform.transform.get_position().z(), 0.8f, 0.001f ) << "それ以上は寄らない";
}

TEST( ChaseSystemsTest, 見失ってすぐの間だけ_逃げた先が分かる_隠れたら分からない )
{
	for ( const bool is_hiding : { false, true } )
	{
		ChaseFixture f;
		f.manager.add_system< EnemyPursuitSystem >( 1, & f.physics, & f.time );
		auto g = f.game();
		auto& enemy = g.enemies[ 0 ];
		enemy.alert.state = AlertState::Alarmed;
		enemy.pursuit.has_sensed = true;
		enemy.pursuit.known_position = Vector( 2.f, 0.f, 0.f );
		if ( is_hiding ) { g.player.hiding.phase = HidingComponent::Phase::Entering; }

		enemy.pursuit.since_detected = PursuitComponent::guess_time * 0.5f;
		f.run( 1 );
		EXPECT_NEAR( enemy.pursuit.known_position.x(), is_hiding ? 2.f : 0.f, 0.01f );

		enemy.pursuit.known_position = Vector( 2.f, 0.f, 0.f );
		enemy.pursuit.since_detected = PursuitComponent::guess_time + 0.1f;
		f.run( 1 );
		EXPECT_NEAR( enemy.pursuit.known_position.x(), 2.f, 0.01f );
	}
}

TEST( ChaseSystemsTest, 隠れる所を_足音で気づかれただけなら_見られたことにしない )
{
	for ( const bool is_heard : { false, true } )
	{
		ChaseFixture f;
		f.game().stage.hideouts.emplace_back();
		auto g = f.game();
		auto& enemy = g.enemies[ 0 ];
		enemy.alert.state = AlertState::Alarmed;
		enemy.pursuit.since_detected = 0.f;
		enemy.pursuit.has_sensed = true;
		enemy.pursuit.cause_sound = is_heard ? "step-stone" : "";
		chase::begin_hiding( g, 0 );
		EXPECT_EQ( ! is_heard, g.player.hiding.is_seen );
	}
}

TEST( ChaseSystemsTest, 倒れた仲間を見つけると_調べ終えた後もしばらく警戒し_遠くまで見える )
{
	ChaseFixture f;
	f.manager.add_system< EnemySenseSystem >( 1, & f.physics, & f.time );
	auto* body = f.create( Vector( 0.f, 0.f, 4.f ) );
	body->add_component< PerceptionComponent >()->downed = true;
	body->add_component< AlertComponent >();
	body->add_component< PatrolComponent >();
	body->add_component< PursuitComponent >();
	body->add_component< FootingComponent >();
	body->add_component< GunComponent >();
	body->add_component< VoiceComponent >()->index = 1;
	body->add_component< RobotBodyComponent >();
	body->add_component< SoundComponent >();
	f.game().stage.enemies.push_back( ChaseFixture::get_id( body ) );

	auto g = f.game();
	auto& enemy = g.enemies[ 0 ];
	enemy.pursuit.view_distance = 14.f;
	enemy.pursuit.alert_view_rate = 1.5f;
	enemy.pursuit.wary_time = 5.f;
	f.manager.add_system< EnemyVoiceSystem >( 2, & f.time );
	f.run( 1 );
	EXPECT_EQ( enemy.alert.state, AlertState::Searching );
	f.run( 2 );
	EXPECT_EQ( enemy.voice.line, "fallen" ) << "気づいたことを、声に出す";
	EXPECT_FALSE( enemy.pursuit.has_found_body );
	EXPECT_TRUE( enemy.pursuit.is_wary() );
	EXPECT_TRUE( g.enemies[ 1 ].pursuit.is_body_found );

	f.run( 1, 60 * 8 );
	EXPECT_TRUE( enemy.pursuit.is_wary() ) << "調べている間は減らない";
	enemy.alert.state = AlertState::Unaware;
	f.run( 1, 60 * 4 );
	EXPECT_FLOAT_EQ( enemy.perception.cone.view_distance, 21.f );
	f.run( 1, 60 * 2 );
	EXPECT_FALSE( enemy.pursuit.is_wary() );
	EXPECT_EQ( enemy.alert.state, AlertState::Unaware ) << "同じ仲間には、もう気づかない";
	EXPECT_FLOAT_EQ( enemy.perception.cone.view_distance, 14.f );
}

TEST( ChaseSystemsTest, 壁の向こうの音はこもり_低い物の陰は少しだけ_見えていればそのまま )
{
	auto get_muffle = [] ( float wall_height )
	{
		ChaseFixture f;
		f.manager.add_system< SoundMuffleSystem >( 1, & f.physics, & f.time );
		if ( wall_height > 0.f ) { f.add_wall( Vector( 0.f, wall_height * 0.5f, 5.f ), Vector( 6.f, wall_height * 0.5f, 0.2f ) ); }
		f.manager.update( 0, 0 );
		sound_request::play_at( f.enemy, "hum", Vector( 0.f, 0.f, 10.f ), true );
		sound_request::play( f.player, "jump" );
		f.manager.update( 1, 1 );
		EXPECT_FLOAT_EQ( f.player->get_component< SoundComponent >()->muffles.at( 0 ).amount, 0.f ) << "自分の音はこもらない";
		return f.enemy->get_component< SoundComponent >()->muffles.at( 0 ).amount;
	};
	EXPECT_FLOAT_EQ( get_muffle( 0.f ), 0.f );
	const float low = get_muffle( 1.35f ), high = get_muffle( 8.f );
	EXPECT_GT( low, 0.1f );
	EXPECT_LT( low, 0.5f );
	EXPECT_FLOAT_EQ( high, 1.f );
}

TEST( ChaseSystemsTest, 速く落ちるほど_風の音がして視野が広がり_着地するとおさまる )
{
	ChaseFixture f;
	f.manager.add_system< FallViewSystem >( 1, & f.time );
	auto g = f.game();
	auto& player = g.player;
	auto step = [&] ( float speed ) { player.camera.fov = 90.f; player.fps.is_grounded = speed <= 0.f; player.fps.fall_speed = speed; f.run( 1 ); return player.camera.fov; };

	EXPECT_FLOAT_EQ( step( 3.f ), 90.f ) << "跳んだだけ・傘を開いている";
	EXPECT_FALSE( ChaseFixture::has_sound( player.entity, "fall-wind" ) );
	const float slow = step( 8.f ), fast = step( 16.f );
	EXPECT_GT( slow, 91.f );
	EXPECT_GT( fast, slow + 5.f );
	EXPECT_LT( fast, 120.f );
	EXPECT_TRUE( ChaseFixture::has_sound( player.entity, "fall-wind" ) );
	for ( int i = 0; i < 30; ++i ) { step( 0.f ); }
	EXPECT_FLOAT_EQ( step( 0.f ), 90.f );
	EXPECT_EQ( player.entity->get_component< SoundComponent >()->requests.back().action, SoundComponent::Action::STOP );
}

TEST( ChaseSystemsTest, 見つめられている間に隠れれば_見られたことにしない )
{
	for ( const auto state : { AlertState::Suspicious, AlertState::Alarmed } )
	{
		ChaseFixture f;
		f.game().stage.hideouts.emplace_back();
		auto g = f.game();
		auto& enemy = g.enemies[ 0 ];
		enemy.alert.state = state;
		enemy.pursuit.since_detected = 0.f;
		enemy.pursuit.has_sensed = true;
		chase::begin_hiding( g, 0 );
		EXPECT_EQ( g.player.hiding.is_seen, state == AlertState::Alarmed );
	}
}

TEST( ChaseSystemsTest, 見られずに隠れていれば_目の前を調べられても_見つからない )
{
	for ( const bool is_seen : { false, true } )
	{
		ChaseFixture f;
		f.manager.add_system< HidingSystem >( 1, & f.time );
		core::nav::NavMesh navmesh;
		f.manager.add_system< EnemySearchSystem >( 2, & f.physics, & f.time, & navmesh );
		const Vector at = position_of( f.enemy );
		auto& h = f.game().stage.hideouts.emplace_back();
		h.exit = h.inside = { at.x(), 0.f, at.z() };
		h.rect = { at.x() - 0.4f, at.z() - 0.4f, at.x() + 0.4f, at.z() + 0.4f };
		auto g = f.game();
		auto& enemy = g.enemies[ 0 ];
		g.player.hiding.phase = HidingComponent::Phase::Inside;
		g.player.hiding.is_seen = is_seen;
		enemy.alert.state = AlertState::Searching;
		enemy.pursuit.since_detected = 10.f;
		enemy.pursuit.known_position = enemy.perception.last_seen_position = at;
		enemy.pursuit.has_arrived = true;
		enemy.pursuit.peek = 0;
		for ( int i = 0; i < 60 * 20; ++i ) { f.run( 1 ); if ( ! is_seen ) { f.run( 2 ); } }
		EXPECT_EQ( g.run.end != ChaseRunComponent::End::None, is_seen );
	}
}

TEST( ChaseSystemsTest, 見失ったと言うのは_探してもいないときに_1_回だけ )
{
	ChaseFixture f;
	f.manager.add_system< EnemyVoiceSystem >( 1, & f.time );
	auto g = f.game();
	auto& enemy = g.enemies[ 0 ];
	enemy.alert.state = AlertState::Alarmed;
	enemy.pursuit.has_sensed = true;
	enemy.pursuit.since_detected = 0.f;
	f.run( 1 );
	EXPECT_EQ( "found", enemy.voice.line );

	// 探しはじめただけでは、言わない
	enemy.alert.state = AlertState::Searching;
	enemy.pursuit.since_detected = 5.f;
	enemy.voice.talk_timer = 100.f;
	f.run( 1, 120 );
	EXPECT_EQ( "found", enemy.voice.line );

	// また見つけた : 追っている続きなので「待て」
	enemy.alert.state = AlertState::Alarmed;
	enemy.pursuit.since_detected = 0.f;
	f.run( 1 );
	EXPECT_EQ( "wait", enemy.voice.line );

	// 着いて、まわりを探してもいない
	enemy.alert.state = AlertState::Searching;
	enemy.pursuit.since_detected = 9.f;
	enemy.pursuit.search_time = PursuitComponent::lost_time + 0.1f;
	enemy.voice.talk_timer = 100.f;
	f.run( 1, 120 );
	EXPECT_EQ( "lost", enemy.voice.line );
	enemy.voice.line = "where";
	enemy.voice.talk_timer = 100.f;
	f.run( 1, 120 );
	EXPECT_EQ( "where", enemy.voice.line ) << "2 回は言わない";
}

TEST( ChaseSystemsTest, 手の届く高さの壁は_時間をかけてよじ登れ_高すぎる壁は登れない )
{
	auto climb = [] ( float height, float hp ) -> std::pair< float, float >    // 登った高さ・かかった時間
	{
		ChaseFixture f;
		f.add_wall( Vector( 0.f, height * 0.5f, 1.4f ), Vector( 1.f, height * 0.5f, 1.f ) );    // 手前の面は z = 0.4
		f.manager.add_system< ClimbSystem >( 1, & f.physics, & f.time );
		f.player->add_component< ClimbComponent >();
		auto g = f.game();
		g.enemies[ 0 ].transform.transform.set_position( Vector( 30.f, 0.f, 30.f ) );
		g.player.transform.transform.set_position( Vector( 0.f, 0.f, 0.f ) );
		g.player.fps.yaw = 0.f;
		g.player.fps.is_grounded = true;
		g.player.health.hp = hp;
		f.run( 0 );
		g.player.input.jump = true;
		int frames = 0;
		do { f.run( 1 ); g.player.input.jump = false; ++frames; } while ( f.player->get_component< ClimbComponent >()->is_climbing && frames < 600 );
		return { g.player.get_position().y(), static_cast< float >( frames ) / 60.f };
	};
	const auto low = climb( 1.2f, 100.f ), high = climb( 2.4f, 100.f ), hurt = climb( 1.2f, 70.f );
	EXPECT_NEAR( low.first, 1.2f, 0.05f );
	EXPECT_NEAR( high.first, 2.4f, 0.05f );
	EXPECT_GT( high.second, low.second + 0.8f ) << "高いほど、時間がかかる";
	EXPECT_NEAR( climb( 3.2f, 100.f ).first, 0.f, 0.05f ) << "1 階ぶんは届かない";
	EXPECT_NEAR( climb( 0.4f, 100.f ).first, 0.f, 0.05f ) << "低い段差は、ふつうに跳ぶ";
	EXPECT_NEAR( climb( 1.2f, 20.f ).first, 0.f, 0.05f ) << "深手では登れない";
	EXPECT_NEAR( hurt.first, 1.2f, 0.05f );
}

TEST( ChaseSystemsTest, 倒したロボットは隠れ場所に押し込め_自分と合わせて2体まで入る )
{
	ChaseFixture f;
	f.manager.add_system< FocusSystem >( 1 );
	f.manager.add_system< InteractSystem >( 1 );
	auto g = f.game();
	blue_sky::chase_stage::Hideout h;
	h.rect = { -0.5f, 1.f, 0.5f, 2.f };
	g.stage.hideouts = { h };
	g.stage.item_position = Vector( 50.f, 0.f, 50.f );
	g.player.transform.transform.set_position( Vector( 0.f, 0.f, 0.f ) );
	g.player.fps.yaw = 0.f;
	auto click = [&] { g.player.input.interact = true; f.run( 1 ); g.player.input.interact = false; f.run( 1 ); };

	f.run( 1 );
	EXPECT_EQ( FocusComponent::Kind::Hideout, g.player.focus.kind );

	auto& enemy = g.enemies[ 0 ];
	enemy.perception.downed = true;
	g.player.tool.carried = ChaseFixture::get_id( f.enemy );
	g.player.fps.yaw = 3.14f;
	f.run( 1 );
	EXPECT_EQ( FocusComponent::Kind::Drop, g.player.focus.kind ) << "ほかを見ていれば、下ろす";
	g.player.fps.yaw = 0.f;
	f.run( 1 );
	EXPECT_EQ( FocusComponent::Kind::Stash, g.player.focus.kind );

	click();
	EXPECT_FALSE( g.player.tool.carried.has_value() );
	EXPECT_EQ( enemy.pursuit.stashed, 0u );
	EXPECT_LT( position_of( f.enemy ).y(), -100.f ) << "外からは見えない";
	EXPECT_EQ( FocusComponent::Kind::Hideout, g.player.focus.kind ) << "1 体なら、自分もまだ入れる";
	EXPECT_TRUE( chase::has_room( g, 0 ) );

	chase::reset( f.physics, g );
	EXPECT_FALSE( enemy.pursuit.stashed.has_value() );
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

TEST( ChaseSystemsTest, 瓶は_石が1つ当たるとその瓶だけ割れて_石は勢いを失う )
{
	ChaseFixture f;
	f.manager.add_system< NoisePropSystem >( 1, & f.physics, & f.time );
	auto* hit = add_noise_prop( f, NoisePropComponent::Kind::Bottle, Vector( 0.f, 2.f, 5.f ) );
	auto* side = add_noise_prop( f, NoisePropComponent::Kind::Bottle, Vector( 0.24f, 2.f, 5.f ) );

	// 1 フレームの間に瓶を通り過ぎ、後ろの壁で跳ね返った石
	auto* stone = f.create( Vector( 0.05f, 2.15f, 5.1f ) );
	auto* item = stone->add_component< ThrownItemComponent >();
	item->item = ChaseItem::Slingshot;
	item->phase = ThrownItemComponent::Phase::Flying;
	item->last_position = Vector( 0.f, 2.15f, 4.5f );
	item->velocity = Vector( 0.f, 0.f, -9.f );
	f.run( 1 );

	EXPECT_TRUE( hit->get_component< NoisePropComponent >()->is_broken );
	EXPECT_TRUE( ChaseFixture::has_sound( hit, "bottle-break" ) );
	EXPECT_TRUE( hit->get_component< PerceivableComponent >()->emitting_noise );
	EXPECT_GT( hit->get_component< PerceivableComponent >()->noise_loudness, 1.3f ) << "石が壁に当たる音より、遠くまで届く";
	EXPECT_FALSE( side->get_component< NoisePropComponent >()->is_broken );
	EXPECT_LT( item->velocity.length(), 3.f );

	// 棚に沿って飛んできて、2 本の横を通り過ぎた石も、手前の 1 本だけを割る
	auto* front = add_noise_prop( f, NoisePropComponent::Kind::Bottle, Vector( 5.f, 2.f, 5.f ) );
	auto* back = add_noise_prop( f, NoisePropComponent::Kind::Bottle, Vector( 5.f, 2.f, 5.24f ) );
	item->last_position = Vector( 5.05f, 2.15f, 4.6f );
	stone->get_component< core::ecs::TransformComponent >()->transform.set_position( Vector( 5.05f, 2.15f, 5.3f ) );
	item->velocity = Vector( 0.f, 0.f, 40.f );
	f.run( 1, 3 );
	EXPECT_TRUE( front->get_component< NoisePropComponent >()->is_broken );
	EXPECT_FALSE( back->get_component< NoisePropComponent >()->is_broken );
}

TEST( ChaseSystemsTest, 植木鉢も_石が当たると_その場で割れて遠くまで聞こえる )
{
	ChaseFixture f;
	f.manager.add_system< NoisePropSystem >( 1, & f.physics, & f.time );
	auto* hit = add_noise_prop( f, NoisePropComponent::Kind::Pot, Vector( 0.f, 2.f, 5.f ) );
	auto* side = add_noise_prop( f, NoisePropComponent::Kind::Pot, Vector( 0.6f, 2.f, 5.f ) );

	auto* stone = f.create( Vector( 0.05f, 2.1f, 5.1f ) );
	auto* item = stone->add_component< ThrownItemComponent >();
	item->item = ChaseItem::Slingshot;
	item->phase = ThrownItemComponent::Phase::Flying;
	item->last_position = Vector( 0.f, 2.1f, 4.5f );
	item->velocity = Vector( 0.f, 0.f, 40.f );
	f.run( 1 );

	EXPECT_TRUE( hit->get_component< NoisePropComponent >()->is_broken );
	EXPECT_TRUE( ChaseFixture::has_sound( hit, "pot-break" ) );
	EXPECT_GT( hit->get_component< PerceivableComponent >()->noise_loudness, 1.3f );
	EXPECT_FALSE( side->get_component< NoisePropComponent >()->is_broken );
	EXPECT_LT( item->velocity.length(), 3.f );
}

TEST( ChaseSystemsTest, 空き缶は_長く押すほど遠くへ飛び_右クリックでやめられる )
{
	auto throw_can = [] ( int frames, bool cancels )
	{
		ChaseFixture f;
		f.manager.add_system< ThrowSystem >( 1, & f.physics, & f.time );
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
	f.manager.add_system< ThrowSystem >( 1, & f.physics, & f.time );
	for ( int i = 0; i < 4; ++i ) { f.add_thrown( ChaseItem::Firework ); }
	auto g = f.game();
	g.player.tool.selected = ChaseItem::Firework;

	int thrown = 0;
	for ( int i = 0; i < 5; ++i ) { f.hold( 5 ); }
	f.manager.for_each< ThrownItemComponent >( [&] ( core::ecs::EntityId, const ThrownItemComponent& t ) { thrown += t.phase == ThrownItemComponent::Phase::Flying ? 1 : 0; } );
	EXPECT_EQ( ToolComponent::firework_start, thrown );

	auto* can = add_noise_prop( f, NoisePropComponent::Kind::Can, Vector( 2.f, can_y, 0.f ) );
	can->get_component< core::ecs::TransformComponent >()->transform.set_position( Vector( 5.f, 3.f, 1.f ) );
	g.player.tool.held_can = ChaseFixture::get_id( can );
	chase::reset( f.physics, g );
	EXPECT_EQ( ToolComponent::firework_start, g.player.tool.firework_count );
	EXPECT_FALSE( g.player.tool.held_can.has_value() );
	EXPECT_NEAR( position_of( can ).x(), 2.f, 0.001f ) << "空き缶も最初の所へ戻る";
}

TEST( ChaseSystemsTest, 捕まると_自分の目のまま巻き戻し_見つけた敵の方を向く )
{
	ChaseFixture f;
	f.manager.add_system< ChaseRunSystem >( 1, & f.physics, & f.time );
	f.manager.add_system< ReplaySystem >( 1, & f.time );
	auto g = f.game();
	g.stage.spawn = Vector( 3.f, 0.f, 3.f );
	g.player.transform.transform.set_position( Vector( 1.f, 0.f, 2.f ) );
	g.player.fps.yaw = 1.2f;
	g.enemies[ 0 ].alert.state = blue_sky::ai::AlertState::Alarmed;
	chase::record_notice( g, & g.enemies[ 0 ], "" );    // 見られた
	f.run( 1, 40 );

	// 気づかれた後に、自分も敵も動いてから捕まる
	g.player.transform.transform.set_position( Vector( 6.f, 0.f, 6.f ) );
	g.enemies[ 0 ].transform.transform.set_position( Vector( 6.f, 0.f, 7.f ) );
	f.run( 1, 30 );
	chase::fail_run( g );
	f.run( 1, 90 );
	ASSERT_TRUE( g.run.is_replaying );
	EXPECT_TRUE( ChaseFixture::has_sound( f.player, "rewind" ) );
	EXPECT_GT( g.run.rewind.size(), 10u );

	const auto last = replay::get_view( g.run, 0.f, 90.f ), notice = replay::get_view( g.run, replay::rewind_time, 90.f ), shown = replay::get_view( g.run, replay::get_reveal_time( g.run ), 90.f );
	EXPECT_NEAR( last.eye.x(), 6.f, 0.1f ) << "捕まった所から始まる";
	EXPECT_NEAR( notice.eye.x(), 1.f, 0.01f ) << "気づかれた所まで戻る";
	EXPECT_NEAR( notice.eye.y(), 1.5f, 0.01f ) << "自分の目の高さのまま";
	EXPECT_NEAR( notice.yaw, 1.2f, 0.01f );
	EXPECT_NEAR( shown.yaw, std::atan2( -1.f, 8.f ), 0.05f ) << "見つけた敵の方を向く";

	f.run( 1, static_cast< int >( replay::get_reveal_time( g.run ) * 60.f ) + 6 );
	EXPECT_TRUE( ChaseFixture::has_sound( f.enemy, "found-0" ) );
	EXPECT_NEAR( g.enemies[ 0 ].transform.transform.get_position().z(), 10.f, 0.1f ) << "敵も、気づいたときの所にいる";

	f.run( 1, 160 );
	EXPECT_FALSE( g.run.is_replaying );
	EXPECT_TRUE( g.is_playing() );
	EXPECT_FALSE( g.run.notice.is_valid );
}

TEST( ChaseSystemsTest, 音で気づかれたなら_輪が届いてから_ロボットがこちらを向く )
{
	ChaseFixture f;
	f.manager.add_system< ChaseRunSystem >( 1, & f.physics, & f.time );
	f.manager.add_system< ReplaySystem >( 1, & f.time );
	auto g = f.game();
	core::math::Quaternion away;
	away.set_yaw_pitch_roll( 0.f, 0.f, 0.f );    // 向こうを向いている
	g.enemies[ 0 ].transform.transform.set_rotation( away );
	chase::record_notice( g, & g.enemies[ 0 ], "step-tin-walk-1" );
	chase::fail_run( g );
	f.run( 1, 80 );
	ASSERT_TRUE( g.run.is_replaying );
	EXPECT_NEAR( replay::get_ring_radius( g.run, replay::get_reveal_time( g.run ) ), 10.f, 0.05f ) << "輪は、ちょうどロボットまで届く";

	while ( replay::get_time( g.run ) < replay::get_reveal_time( g.run ) - 0.1f ) { f.run( 1 ); }
	EXPECT_TRUE( ChaseFixture::has_sound( f.player, "step-tin-walk-1" ) );
	EXPECT_EQ( blue_sky::ai::AlertState::Unaware, g.enemies[ 0 ].alert.state );
	EXPECT_GT( g.enemies[ 0 ].transform.transform.forward().z(), 0.9f );

	while ( replay::get_time( g.run ) < replay::get_reveal_time( g.run ) + 0.4f ) { f.run( 1 ); }
	EXPECT_EQ( blue_sky::ai::AlertState::Alarmed, g.enemies[ 0 ].alert.state );
	EXPECT_LT( g.enemies[ 0 ].transform.transform.forward().z(), -0.9f );

	g.player.input.use = true;
	f.run( 1 );
	EXPECT_TRUE( g.is_playing() ) << "クリックで飛ばせる";
}

TEST( ChaseSystemsTest, 見せ直すのは_捕まえた当人が自分で気づいた瞬間だけ )
{
	ChaseFixture f;
	f.manager.add_system< EnemyVoiceSystem >( 1, & f.time );
	auto* other = f.create( Vector( 5.f, 0.f, 10.f ) );
	other->add_component< PerceptionComponent >();
	other->add_component< AlertComponent >();
	other->add_component< PatrolComponent >();
	other->add_component< PursuitComponent >();
	other->add_component< FootingComponent >();
	other->add_component< GunComponent >();
	other->add_component< VoiceComponent >()->index = 1;
	other->add_component< RobotBodyComponent >();
	other->add_component< SoundComponent >();
	f.game().stage.enemies.push_back( ChaseFixture::get_id( other ) );
	auto g = f.game();
	auto see = [&] ( std::size_t i ) { auto& e = g.enemies[ i ]; e.alert.state = AlertState::Alarmed; e.pursuit.has_sensed = true; e.pursuit.since_detected = 0.f; };
	auto lose = [&] ( std::size_t i ) { g.enemies[ i ].pursuit.since_detected = 1.f; };

	// 0 が見つける。1 は知らされて駆けつける
	see( 0 );
	f.run( 1 );
	g.enemies[ 1 ].alert.state = AlertState::Alarmed;
	g.enemies[ 1 ].pursuit.has_sensed = false;
	f.run( 1 );
	ASSERT_EQ( g.run.notices.size(), 2u );
	EXPECT_TRUE( g.run.notices[ 0 ].is_valid );
	EXPECT_FALSE( g.run.notices[ 1 ].is_valid ) << "知らされただけ";

	// 1 も、別の所で自分で見つける
	g.player.transform.transform.set_position( Vector( 3.f, 0.f, 0.f ) );
	see( 1 );
	f.run( 1 );
	EXPECT_TRUE( g.run.notices[ 1 ].is_valid );

	// すぐに見つけ直しても、初めに見つけた瞬間のまま
	lose( 0 );
	f.run( 1, 60 );
	see( 0 );
	f.run( 1 );
	EXPECT_NEAR( g.run.notices[ 0 ].place.x(), 0.f, 0.01f );

	g.run.attacker = 0;
	chase::fail_run( g );
	EXPECT_EQ( g.run.notice.enemy, 0u ) << "後から 1 が気づいていても、捕まえた 0 の分を見せる";
	EXPECT_NEAR( g.run.notice.place.x(), 0.f, 0.01f );
}

TEST( ChaseSystemsTest, 落ちて倒れたときは_ロボットに気づかれた瞬間を見せない )
{
	ChaseFixture f;
	auto g = f.game();
	chase::record_notice( g, & g.enemies[ 0 ], "" );
	g.player.health.hp = 0.f;
	chase::fail_run( g );
	EXPECT_FALSE( g.run.notice.is_valid );
}

TEST( ChaseSystemsTest, 仕掛けに触れて捕まっても_見せ直せる )
{
	ChaseFixture f;
	f.manager.add_system< ChaseRunSystem >( 1, & f.physics, & f.time );
	f.manager.add_system< ReplaySystem >( 1, & f.time );
	auto g = f.game();
	chase::record_notice( g, nullptr, "alarm" );
	chase::fail_run( g );
	f.run( 1, 80 );
	ASSERT_TRUE( g.run.is_replaying );
	EXPECT_GT( replay::get_view( g.run, replay::get_reveal_time( g.run ), 90.f ).pitch, 0.5f ) << "足元の仕掛けを見下ろす";
	f.run( 1, 260 );
	EXPECT_TRUE( g.is_playing() );
}

TEST( ChaseSystemsTest, 煙玉も数に限りがあり_やり直すと戻る )
{
	ChaseFixture f;
	auto g = f.game();
	g.player.tool.selected = ChaseItem::Smoke;
	EXPECT_EQ( ToolComponent::smoke_start, throwing::get_count( g.player.tool, ChaseItem::Smoke ) );
	g.player.tool.smoke_count = 0;
	EXPECT_FALSE( throwing::can_throw( g ) );
	chase::reset( f.physics, g );
	EXPECT_EQ( ToolComponent::smoke_start, g.player.tool.smoke_count );
}

TEST( ChaseSystemsTest, 布は_通り抜ける向きへ押され_離れると戻る )
{
	ChaseFixture f;
	f.manager.add_system< SwaySystem >( 1, & f.time );
	auto g = f.game();

	auto* sway = f.manager.create_entity()->add_component< SwayComponent >();
	sway->origin = Vector( 0.f, 2.f, 3.f );
	sway->size = Vector( 1.f, 1.5f, 0.01f );
	for ( int i = 0; i < 4; ++i ) { sway->parts.push_back( { ChaseFixture::get_id( f.create( Vector( 0.f, 0.f, 0.f ) ) ), Vector( 0.f, 0.f, 0.f ) } ); }
	auto lowest = [&] { return position_of( f.manager.find( sway->parts.back().entity_id ) ); };

	f.run( 1, 60 );
	EXPECT_NEAR( lowest().z(), 3.f, 0.35f ) << "ふだんは、風で少し揺れるだけ";
	EXPECT_NEAR( lowest().y(), 0.5f, 0.1f );
	EXPECT_FALSE( ChaseFixture::has_sound( f.player, "cloth" ) );

	g.player.transform.transform.set_position( Vector( 0.f, 0.f, 2.7f ) );
	f.run( 1, 25 );
	EXPECT_GT( lowest().z(), 3.8f ) << "進む向きへ、めくれる";
	EXPECT_TRUE( ChaseFixture::has_sound( f.player, "cloth" ) );

	g.player.transform.transform.set_position( Vector( 0.f, 0.f, 8.f ) );
	f.run( 1, 300 );
	EXPECT_NEAR( lowest().z(), 3.f, 0.35f );
}

TEST( ChaseSystemsTest, 段ボールは_体に押し分けられる )
{
	ChaseFixture f;
	f.manager.add_system< SwaySystem >( 1, & f.time );
	auto g = f.game();
	auto* sway = f.manager.create_entity()->add_component< SwayComponent >();
	sway->kind = SwayComponent::Kind::Stack;
	sway->origin = Vector( 0.f, 0.f, 3.f );
	sway->size = Vector( 2.f, 1.3f, 1.f );
	const Vector home( 0.4f, 0.f, 3.f );
	sway->parts.push_back( { ChaseFixture::get_id( f.create( home ) ), home } );
	auto x = [&] { return position_of( f.manager.find( sway->parts[ 0 ].entity_id ) ).x(); };

	g.player.transform.transform.set_position( Vector( 0.f, 0.f, 3.f ) );
	f.run( 1, 60 );
	EXPECT_GT( x(), 0.6f );
	g.player.transform.transform.set_position( Vector( 0.f, 0.f, 8.f ) );
	f.run( 1, 120 );
	EXPECT_NEAR( x(), 0.4f, 0.02f );
}

TEST( ChaseSystemsTest, 鐘は_石を当てると鳴って揺れ_遠くまで聞こえて_じきに静まる )
{
	ChaseFixture f;
	f.manager.add_system< ThrowSystem >( 1, & f.physics, & f.time );
	f.manager.add_system< ThrownItemSystem >( 2, & f.physics, & f.time );
	f.manager.add_system< BellSystem >( 2, & f.time );
	f.add_thrown( ChaseItem::Slingshot );
	auto* bell = f.create( Vector( 0.f, 5.2f, 12.f ) );
	auto* state = bell->add_component< BellComponent >();
	auto* noise = bell->add_component< PerceivableComponent >();
	bell->add_component< SoundComponent >();
	auto g = f.game();
	g.enemies[ 0 ].transform.transform.set_position( Vector( 30.f, 0.f, 30.f ) );
	g.player.tool.selected = ChaseItem::Slingshot;
	g.player.tool.stone_count = 1;
	g.player.fps.pitch = - std::atan2( 4.85f - 1.5f, 12.f ) - 0.03f;
	f.run( 2 );
	EXPECT_FALSE( noise->emitting_noise );

	f.hold( 60 );
	float swing = 0.f;
	bool rang = false;
	for ( int i = 0; i < 60; ++i ) { f.run( 2 ); rang = rang || noise->emitting_noise; swing = std::max( swing, std::abs( state->swing ) ); }
	EXPECT_TRUE( rang );
	EXPECT_GT( noise->noise_loudness, 2.f );
	EXPECT_GT( swing, 0.2f );
	EXPECT_TRUE( ChaseFixture::has_sound( bell, "bell" ) );
	EXPECT_TRUE( ChaseFixture::has_sound( bell, "bell-low" ) ) << "低い響き";
	EXPECT_LT( state->ring_age, 2.f );
	f.run( 2, 120 );
	EXPECT_FALSE( noise->emitting_noise );
}

TEST( ChaseSystemsTest, パチンコの石は_何に当たっても_手元まで戻ってこない )
{
	for ( const bool is_bell : { true, false } )
	{
		ChaseFixture f;
		f.manager.add_system< ThrowSystem >( 1, & f.physics, & f.time );
		f.manager.add_system< ThrownItemSystem >( 2, & f.physics, & f.time );
		f.manager.add_system< BellSystem >( 2, & f.time );
		auto* stone = f.add_thrown( ChaseItem::Slingshot );
		if ( is_bell )
		{
			auto* bell = f.create( Vector( 0.f, 5.2f, 12.f ) );
			bell->add_component< BellComponent >();
			bell->add_component< PerceivableComponent >();
			bell->add_component< SoundComponent >();
		}
		else { f.add_wall( Vector( 0.f, 5.f, 12.f ), Vector( 5.f, 5.f, 0.2f ) ); f.manager.update( 0, 0 ); }
		auto g = f.game();
		g.enemies[ 0 ].transform.transform.set_position( Vector( 30.f, 0.f, 30.f ) );
		g.player.tool.selected = ChaseItem::Slingshot;
		g.player.tool.stone_count = 1;
		g.player.fps.pitch = - std::atan2( 4.85f - 1.5f, 12.f ) - 0.03f;
		f.hold( 60 );
		float farthest = 0.f, nearest = 100.f;
		for ( int i = 0; i < 60 * 6; ++i )
		{
			f.run( 2 );
			const float z = position_of( stone ).z();
			if ( position_of( stone ).y() < -5.f ) { break; }
			farthest = std::max( farthest, z );
			if ( farthest > 11.f ) { nearest = std::min( nearest, z ); }
		}
		EXPECT_GT( farthest, 11.f );
		EXPECT_GT( nearest, 7.f ) << ( is_bell ? "鐘" : "壁" ) << "から跳ね返って、ここまで戻った";
	}
}

TEST( ChaseSystemsTest, 鐘は_鳴るたびに光り_鳴り終わると消える )
{
	BellComponent bell;
	EXPECT_FLOAT_EQ( bell_wave::get_glow( bell ), 0.f ) << "鳴る前は光らない";
	bell.ring_age = 0.f;
	EXPECT_FLOAT_EQ( bell_wave::get_glow( bell ), 1.f );
	bell.ring_age = bell.period - 0.01f;
	const float before = bell_wave::get_glow( bell );
	bell.ring_age = bell.period;
	EXPECT_GT( bell_wave::get_glow( bell ), before + 0.3f ) << "次に鳴ると、また光る";
	bell.ring_age = bell.period * 2.f + 3.f;
	EXPECT_FLOAT_EQ( bell_wave::get_glow( bell ), 0.f );
}

TEST( ChaseSystemsTest, 鐘の音の波は_近くから順に届き_届いた瞬間に視界がふるえ_じきに静まる )
{
	BellComponent bell;
	bell.ring_age = 0.4f;
	EXPECT_GT( bell_wave::get_shake( bell, 5.f ), 0.f );
	EXPECT_EQ( bell_wave::get_shake( bell, 20.f ), 0.f ) << "まだ届いていない";
	bell.ring_age = 0.8f;
	EXPECT_GT( bell_wave::get_shake( bell, 20.f ), 0.f );
	EXPECT_EQ( bell_wave::get_shake( BellComponent(), 1.f ), 0.f ) << "鳴らしていない";

	ChaseFixture f;
	f.manager.add_system< BellViewSystem >( 1 );
	auto* ringing = f.create( Vector( 0.f, 3.f, 6.f ) )->add_component< BellComponent >();
	auto& camera = f.game().player.camera;
	auto get_fov = [&] ( float age ) { ringing->ring_age = age; camera.fov = 90.f; f.run( 1 ); return camera.fov; };
	EXPECT_FLOAT_EQ( get_fov( BellComponent::silent ), 90.f );
	EXPECT_LT( get_fov( 0.3f ), 89.f );
	EXPECT_FLOAT_EQ( get_fov( 8.f ), 90.f );
}

TEST( ChaseSystemsTest, 滑車は_つかむと下の端まで滑り_けがをせず_途中で跳ぶと手を離す )
{
	for ( const bool lets_go : { false, true } )
	{
		ChaseFixture f;
		auto* ride = f.player->add_component< RideComponent >();
		f.manager.add_system< FocusSystem >( 1 );
		f.manager.add_system< InteractSystem >( 2 );
		f.manager.add_system< ZiplineSystem >( 3, & f.time );
		auto g = f.game();
		g.stage.item_position = Vector( 50.f, 0.f, 0.f );
		g.stage.ziplines = { { { 0.f, 10.f + RideComponent::hang + RideComponent::hop, 0.5f }, { 0.f, 4.f + RideComponent::hang, 30.f } } };
		chase::teleport( g.player, Vector( 0.f, 10.f, 0.f ) );

		f.run( 1 );
		ASSERT_EQ( g.player.focus.kind, FocusComponent::Kind::Zipline );
		g.player.input.interact = true;
		f.run( 2 );
		g.player.input.interact = false;
		ASSERT_TRUE( ride->line.has_value() );

		int frames = 0;
		for ( ; frames < 600 && ride->line; ++frames ) { g.player.input.jump = lets_go && frames == 90; g.player.fps.fall_speed = 3.f; f.run( 3 ); }
		EXPECT_FALSE( ride->line.has_value() );
		EXPECT_FLOAT_EQ( g.player.fps.fall_speed, 0.f );
		EXPECT_GT( g.player.posture.roof_noise_radius, 5.f );
		if ( lets_go ) { EXPECT_LT( g.player.get_position().z(), 25.f ); }
		else
		{
			EXPECT_NEAR( g.player.get_position().z(), 30.f, 0.1f );
			EXPECT_NEAR( g.player.get_position().y(), 4.f, 0.1f );
			EXPECT_LT( frames, 60 * 6 ) << "30m を 6 秒かからずに滑る";
		}
	}
}

namespace
{

SentryComponent* set_sentry( ChaseFixture& f, bool is_gatekeeper )
{
	f.manager.add_system< SentrySystem >( 1, & f.physics, & f.time );
	auto* sentry = f.enemy->add_component< SentryComponent >();
	const Vector home = position_of( f.enemy );
	sentry->area = { home.x() - 1.f, home.z() - 1.f, home.x() + 1.f, home.z() + 1.f };
	sentry->posts = { { { home.x(), home.y(), home.z() }, 0.f, 5.f } };
	sentry->is_gatekeeper = is_gatekeeper;
	return sentry;
}

} // namespace

TEST( ChaseSystemsTest, 高い所の鐘が鳴ると_動かない見張りは_持ち場を離れずにそちらを向く )
{
	ChaseFixture f;
	f.manager.add_system< BellSystem >( 1, & f.time );
	f.manager.add_system< PerceptionSystem >( 1, & f.physics );
	f.manager.add_system< EnemySenseSystem >( 1, & f.physics, & f.time );
	core::nav::NavMesh navmesh;
	f.manager.add_system< EnemySearchSystem >( 1, & f.physics, & f.time, & navmesh );
	set_sentry( f, false );
	auto* bell = f.create( Vector( 20.f, 12.f, 10.f ) );
	bell->add_component< BellComponent >()->loudness = 3.6f;
	bell->add_component< PerceivableComponent >()->is_minor = true;
	bell->add_component< SoundComponent >();
	auto g = f.game();
	auto& enemy = g.enemies[ 0 ];
	enemy.pursuit.is_reachable = true;
	g.player.transform.transform.set_position( Vector( 0.f, 0.f, -30.f ) );
	const Vector home = position_of( f.enemy );
	f.run( 1, 60 );
	EXPECT_EQ( enemy.alert.state, AlertState::Unaware );

	bell->get_component< BellComponent >()->noise_timer = 0.8f;    // 鳴った
	f.run( 1, 60 * 2 );
	EXPECT_EQ( enemy.alert.state, AlertState::Searching );
	EXPECT_GT( enemy.transform.transform.forward().x(), 0.7f ) << "鐘の方を向く";
	EXPECT_TRUE( enemy.patrol.is_stationed );
	EXPECT_LT( ( position_of( f.enemy ) - home ).length(), 1.6f ) << "自分の屋根の端までしか動かない";
}

TEST( ChaseSystemsTest, 門番は_警報が鳴っても_相手を見つけても_持ち場を離れない )
{
	for ( const bool is_gatekeeper : { true, false } )
	{
		ChaseFixture f;
		set_sentry( f, is_gatekeeper );
		auto g = f.game();
		auto& enemy = g.enemies[ 0 ];
		const Vector home = position_of( f.enemy );

		chase::raise_alarm( g, "テスト", home + Vector( 5.f, 0.f, 0.f ) );
		EXPECT_EQ( enemy.alert.state == AlertState::Alarmed, ! is_gatekeeper ) << "よその警報では、持ち場の見張りを続ける";

		enemy.alert.state = AlertState::Alarmed;
		enemy.pursuit.since_detected = 0.f;
		enemy.pursuit.is_reachable = true;
		f.run( 1 );
		EXPECT_EQ( enemy.patrol.is_stationed, is_gatekeeper );
		f.run( 1, 120 );
		if ( is_gatekeeper ) { EXPECT_LT( ( position_of( f.enemy ) - home ).length(), 0.05f ); }
	}
}

TEST( ChaseSystemsTest, 門番は_物音がすると_しばらくそちらへ目をそらし_また元の向きを見張る )
{
	ChaseFixture f;
	auto* sentry = set_sentry( f, true );
	auto g = f.game();
	auto& enemy = g.enemies[ 0 ];
	const Vector home = position_of( f.enemy );
	auto yaw = [&] { const Vector v = enemy.transform.transform.forward(); return std::atan2( v.x(), v.z() ); };
	f.run( 1, 120 );
	EXPECT_NEAR( yaw(), 0.f, 0.05f );

	chase::investigate( enemy, home + Vector( 9.f, 0.f, 0.f ) );
	f.run( 1, 60 );
	EXPECT_NEAR( yaw(), 1.5708f, 0.05f ) << "音のした方を向く";
	f.run( 1, static_cast< int >( 60 * ( SentryComponent::distracted_time - 2.f ) ) );
	EXPECT_NEAR( yaw(), 1.5708f, 0.05f ) << "まだ向いている";
	EXPECT_LT( ( position_of( f.enemy ) - home ).length(), 0.05f );

	f.run( 1, 90 );
	EXPECT_FLOAT_EQ( enemy.alert.awareness, 0.f );
	EXPECT_LE( sentry->distracted_timer, 0.f );
	enemy.alert.state = AlertState::Unaware;
	f.run( 1, 120 );
	EXPECT_NEAR( yaw(), 0.f, 0.05f );
}

TEST( ChaseSystemsTest, 敵は_しばらく見つめてから見つけたと決め_その間に隠れれば見つからない )
{
	auto step = [] ( ChaseFixture& f, chase::Enemy& enemy, bool is_seen )
	{
		if ( is_seen ) { enemy.pursuit.since_detected = 0.f; enemy.pursuit.has_sensed = true; }
		else { enemy.pursuit.since_detected += f.time.delta; }
		f.run( 1 );
		enemy.alert.awareness = blue_sky::ai::step_awareness( enemy.alert.awareness, is_seen, f.time.delta, enemy.alert.gain_per_sec, enemy.alert.decay_per_sec );
		enemy.alert.state = blue_sky::ai::next_alert_state( enemy.alert.state, enemy.alert.awareness );
	};
	for ( const bool hides : { true, false } )
	{
		ChaseFixture f;
		f.manager.add_system< PostureSystem >( 1, & f.physics, & f.time );
		auto g = f.game();
		auto& enemy = g.enemies[ 0 ];    // 10m 先
		const float grace = blue_sky::chase_run::get_notice_time( 10.f, false );
		EXPECT_GT( grace, 1.2f );
		for ( int i = 0; i < 60; ++i ) { step( f, enemy, true ); }
		EXPECT_EQ( enemy.alert.state, AlertState::Suspicious ) << "あやしんで、見つめている";
		for ( int i = 0; i < 90; ++i ) { step( f, enemy, ! hides ); EXPECT_TRUE( ! hides || enemy.alert.state <= AlertState::Suspicious ); }
		if ( ! hides ) { EXPECT_EQ( enemy.alert.state, AlertState::Alarmed ); }
	}
	EXPECT_LT( blue_sky::chase_run::get_notice_time( 2.f, true ), 0.3f ) << "門番の目の前は、走り抜けられない";
}

TEST( ChaseSystemsTest, 銃を持たないロボットは_見つけても撃たない )
{
	for ( const bool is_armed : { true, false } )
	{
		ChaseFixture f;
		f.manager.add_system< GunSystem >( 1, & f.physics, & f.time );
		auto g = f.game();
		auto& enemy = g.enemies[ 0 ];
		enemy.gun.is_armed = is_armed;
		enemy.alert.state = AlertState::Alarmed;
		enemy.pursuit.prev_state = static_cast< int >( AlertState::Alarmed );
		bool has_aimed = false;
		for ( int i = 0; i < 180; ++i ) { f.run( 1 ); has_aimed |= enemy.gun.is_aiming; }
		EXPECT_EQ( has_aimed, is_armed );
	}
}

TEST( ChaseSystemsTest, 石の飛んだ跡は_当たるまで残り_やがて消える )
{
	ChaseFixture f;
	f.manager.add_system< TrailSystem >( 1, & f.time );
	auto* stone = f.create( Vector( 0.f, 1.f, 0.f ) );
	auto* item = stone->add_component< ThrownItemComponent >();
	auto* trail = stone->add_component< TrailComponent >();
	item->phase = ThrownItemComponent::Phase::Flying;
	f.run( 1, 10 );
	ASSERT_EQ( trail->points.size(), 10u );
	EXPECT_TRUE( trail->points[ 0 ].is_start );
	EXPECT_FALSE( trail->points[ 1 ].is_start );

	item->bounces = 1;
	f.run( 1, 10 );
	EXPECT_EQ( trail->points.size(), 10u ) << "跳ね返った後は足さない";
	item->bounces = 0;
	f.run( 1 );
	EXPECT_TRUE( trail->points.back().is_start ) << "次に撃った石の跡とは、つながない";
	item->phase = ThrownItemComponent::Phase::Rest;
	f.run( 1, static_cast< int >( 60 * TrailComponent::life ) + 2 );
	EXPECT_TRUE( trail->points.empty() );
}

TEST( ChaseSystemsTest, 品物につながった灯は_盗むと消え_やり直すとまたともる )
{
	ChaseFixture f;
	f.manager.add_system< ItemPoweredSystem >( 3, & f.time );
	auto* lamp = f.create( Vector( 0.f, 2.f, 5.f ) );
	lamp->add_component< ItemPoweredComponent >();
	auto* halo = lamp->add_component< HaloComponent >();

	auto run = [&] { for ( int i = 0; i < 60; ++i ) { f.manager.update(); } };
	run();
	EXPECT_FLOAT_EQ( halo->power, 1.f );
	f.game().run.has_item = true;
	run();
	EXPECT_FLOAT_EQ( halo->power, 0.f );
	f.game().run.has_item = false;
	run();
	EXPECT_FLOAT_EQ( halo->power, 1.f );
}
