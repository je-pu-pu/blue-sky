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
#include <blue_sky/ecs/chase/RobotLook.h>
#include <blue_sky/ecs/chase/Throwing.h>
#include <blue_sky/ecs/component/chase/BellComponent.h>
#include <blue_sky/ecs/component/chase/RideComponent.h>
#include <blue_sky/ecs/component/chase/StoneComponent.h>
#include <blue_sky/ecs/system/chase/BellSystem.h>
#include <blue_sky/ecs/system/chase/ZiplineSystem.h>
#include <blue_sky/ecs/component/chase/ThrownItemComponent.h>
#include <blue_sky/ecs/system/chase/FocusSystem.h>
#include <blue_sky/ecs/system/chase/ThrownItemSystem.h>
#include <blue_sky/ecs/system/chase/SentrySystem.h>
#include <blue_sky/ecs/system/chase/ThrowSystem.h>
#include <blue_sky/ecs/system/chase/EnemySenseSystem.h>
#include <blue_sky/ecs/system/chase/NoisePropSystem.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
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
	for ( int i = 0; i < 4; ++i ) { f.add_thrown( ChaseItem::Slingshot ); }
	auto g = f.game();
	g.player.tool.selected = ChaseItem::Slingshot;
	g.player.tool.stone_count = 4;

	f.hold( 1 );
	EXPECT_GT( g.player.tool.hint_timer, 1.f );
	EXPECT_EQ( g.player.tool.hint_item, ChaseItem::Slingshot );
	f.run( 1, 90 );
	EXPECT_FLOAT_EQ( g.player.tool.hint_timer, 0.f );

	f.hold( 45 );
	EXPECT_TRUE( g.player.tool.has_held );
	f.hold( 1 );
	EXPECT_FLOAT_EQ( g.player.tool.hint_timer, 0.f );
	EXPECT_EQ( g.player.tool.stone_count, 1 );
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
		g.player.fps.pitch = std::atan2( 1.5f - 0.92f, 25.f ) - 0.045f;    // 落ちるぶん、少し上を狙う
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

TEST( ChaseSystemsTest, 石は_拾うと3つ増えて_やり直すと戻る )
{
	ChaseFixture f;
	f.manager.add_system< FocusSystem >( 1 );
	f.manager.add_system< InteractSystem >( 2 );
	auto* stone = f.create( Vector( 0.f, 0.05f, 1.2f ) );
	stone->add_component< StoneComponent >()->home = Vector( 0.f, 0.05f, 1.2f );
	auto g = f.game();
	g.stage.item_position = Vector( 50.f, 0.f, 0.f );
	g.stage.stones.push_back( ChaseFixture::get_id( stone ) );
	g.player.fps.pitch = 0.85f;

	f.run( 1 );
	ASSERT_EQ( g.player.focus.kind, FocusComponent::Kind::Stone );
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
	chase::record_notice( g, nullptr, "step-tin-walk-1" );
	chase::fail_run( g );
	f.run( 1, 90 );
	EXPECT_TRUE( g.run.is_replaying );
	EXPECT_LT( g.run.replay_eye.y(), 2.9f );
	EXPECT_GT( g.run.replay_eye.y(), 1.5f );
	EXPECT_TRUE( ChaseFixture::has_sound( f.player, "step-tin-walk-1" ) );
	g.player.input.use = true;
	f.run( 1 );
	EXPECT_TRUE( g.is_playing() ) << "クリックで飛ばせる";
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
	f.run( 2, 120 );
	EXPECT_FALSE( noise->emitting_noise );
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

TEST( ChaseSystemsTest, 門番は_物音がすると持ち場を離れ_屋根の見張りは離れない )
{
	for ( const bool is_guard : { true, false } )
	{
		ChaseFixture f;
		f.manager.add_system< SentrySystem >( 1, & f.physics, & f.time );
		auto* sentry = f.enemy->add_component< SentryComponent >();
		const Vector home = position_of( f.enemy );
		sentry->area = { home.x() - 1.f, home.z() - 1.f, home.x() + 1.f, home.z() + 1.f };
		sentry->posts = { { { home.x(), home.y(), home.z() }, 0.f, 5.f } };
		sentry->is_guard = is_guard;
		auto g = f.game();
		auto& enemy = g.enemies[ 0 ];
		f.run( 1 );
		EXPECT_TRUE( enemy.patrol.is_stationed );
		chase::investigate( enemy, home + Vector( 9.f, 0.f, 0.f ) );
		enemy.pursuit.is_reachable = true;
		f.run( 1 );
		EXPECT_EQ( enemy.patrol.is_stationed, ! is_guard );
		enemy.alert.state = AlertState::Unaware;
		f.run( 1 );
		EXPECT_TRUE( enemy.patrol.is_stationed ) << "調べ終えて持ち場にいれば、また見張る";
	}
}
