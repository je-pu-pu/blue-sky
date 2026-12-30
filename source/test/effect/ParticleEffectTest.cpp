#include "pch.h"

#include <blue_sky/ecs/system/ParticleEffectSystem.h>
#include <core/ecs/EntityManager.h>
#include <core/TimeManager.h>
#include <blue_sky/chase/ChaseSmoke.h>

// 粒子の効果（煙・土ぼこりなど）の動きと片付け。煙玉の設定が、遮る判定（半径 3.5m・5 秒）と合っていること

namespace effect = blue_sky::effect;
namespace smoke = blue_sky::chase_smoke;
using blue_sky::ecs::ParticleEffectComponent;
using blue_sky::ecs::ParticleEffectSystem;
using core::math::Vector;

namespace
{

/// 煙とは違う効果の例 : 足元の土ぼこり（短く、落ちる）
const effect::ParticleEffectSetting& get_dust()
{
	static const effect::ParticleEffectSetting setting = []
	{
		effect::ParticleLayer l;
		l.count   = 8;
		l.shape   = effect::ParticleShape::Ring;
		l.radius  = { 0.2f, 0.6f };
		l.height  = { 0.1f, 0.3f };
		l.life    = { 0.2f, 0.3f };
		l.fade_out = 0.4f;
		l.gravity = 1.f;
		effect::ParticleEffectSetting s;
		s.layers  = { l };
		return s;
	}();
	return setting;
}

/// 横から見通したときに、向こうが透ける割合（板の絵は、半分の大きさの 6 割くらいまで詰まっている）
float get_transparency( float x, float y, float age, unsigned int seed )
{
	float rest = 1.f;
	for ( const auto& p : effect::make_particles( smoke::get_setting(), seed ) )
	{
		const auto s = effect::get_state( smoke::get_setting(), p, age );
		if ( std::hypot( s.offset.x() - x, s.offset.y() - y ) < s.size * 0.6f ) { rest *= 1.f - s.alpha; }
	}
	return rest;
}

} // namespace

TEST( ParticleEffectTest, 粒は設定した数だけ_設定した範囲に出る )
{
	const auto& setting = get_dust();
	const auto particles = effect::make_particles( setting, 1 );
	ASSERT_EQ( particles.size(), 8u );
	for ( const auto& p : particles )
	{
		const float r = std::hypot( p.offset.x(), p.offset.z() );
		EXPECT_GE( r, 0.199f );
		EXPECT_LE( r, 0.601f );
		EXPECT_GE( p.offset.y(), 0.1f );
		EXPECT_LE( p.offset.y(), 0.3f );
	}
	EXPECT_FLOAT_EQ( effect::get_duration( setting ), 0.7f );
}

TEST( ParticleEffectTest, 急に飛んだり_ぱっと消えたりせず_最後は全部消える )
{
	constexpr float dt = 1.f / 60.f;
	for ( const auto* setting : { & smoke::get_setting(), & get_dust() } )
	{
		const float duration = effect::get_duration( *setting );
		for ( const auto& p : effect::make_particles( *setting, 3 ) )
		{
			for ( float age = 0.f; age < duration; age += dt )
			{
				const auto a = effect::get_state( *setting, p, age );
				const auto b = effect::get_state( *setting, p, age + dt );
				if ( a.alpha > 0.f ) { EXPECT_LT( ( b.offset - a.offset ).length(), 0.45f ); }
				EXPECT_GT( b.alpha - a.alpha, -0.08f );
			}
			EXPECT_NEAR( effect::get_state( *setting, p, duration ).alpha, 0.f, 0.0001f );
		}
	}
}

struct FakeTime : public core::TimeManager
{
	float delta_time = 0.f;
	float get_delta_time() const override { return delta_time; }
	float get_total_elapsed_time() const override { return 0.f; }
};

/// 決まった刻みで進める、効果の世界
struct EffectWorld
{
	FakeTime time;
	core::ecs::EntityManager manager;

	EffectWorld() { manager.add_system< ParticleEffectSystem >( 0, & time, nullptr, nullptr ); }

	core::ecs::EntityId add( const effect::ParticleEffectSetting& setting, const Vector& position )
	{
		auto* e = manager.create_entity();
		auto* t = e->add_component< core::ecs::TransformComponent >();
		t->transform.set_identity();
		t->transform.set_position( position );
		e->add_component< ParticleEffectComponent >()->setting = & setting;
		return static_cast< core::ecs::EntityId >( e->get_id() );
	}

	ParticleEffectComponent* get( core::ecs::EntityId id ) { return manager.find( id )->get_component< ParticleEffectComponent >(); }

	void advance( float dt )
	{
		time.delta_time = dt;
		manager.update();
	}
};

TEST( ParticleEffectTest, 違う種類の効果を同時に出せて_終わったものから片付く )
{
	EffectWorld world;
	const auto dust = world.add( get_dust(), Vector( 0.f, 0.f, 0.f ) );
	const auto cloud = world.add( smoke::get_setting(), Vector( 5.f, 0.f, 0.f ) );

	world.advance( 0.5f );
	ASSERT_TRUE( world.manager.is_alive( dust ) );
	ASSERT_TRUE( world.manager.is_alive( cloud ) );
	EXPECT_EQ( world.get( dust )->particles.size(), 8u );    // 部品を付けるだけで、粒が用意される

	world.advance( 0.3f );
	EXPECT_FALSE( world.manager.is_alive( dust ) );
	EXPECT_TRUE( world.manager.is_alive( cloud ) );

	world.advance( 6.f );
	EXPECT_FALSE( world.manager.is_alive( cloud ) );
}

TEST( ParticleEffectTest, 途中で消すと_決めた時間で薄れて片付く )
{
	EffectWorld world;
	const auto id = world.add( smoke::get_setting(), Vector( 0.f, 0.f, 0.f ) );
	world.advance( 0.01f );
	world.get( id )->fade_time = 0.5f;
	world.advance( 0.25f );
	ASSERT_TRUE( world.manager.is_alive( id ) );
	EXPECT_NEAR( world.get( id )->fade, 0.5f, 0.001f );
	world.advance( 0.3f );
	EXPECT_FALSE( world.manager.is_alive( id ) );
}

TEST( ChaseSmokeTest, 投げて半秒で立った人が隠れる広さになり_遮っている間は濃い )
{
	for ( float age : { 0.5f, 1.5f, 3.f, 4.2f } )
	{
		for ( float x : { -2.4f, -1.2f, 0.f, 1.2f, 2.4f } )
		{
			for ( float y : { -0.9f, 0.f, 0.6f } )
			{
				for ( unsigned int seed = 1; seed <= 20; ++seed ) { EXPECT_LT( get_transparency( x, y, age, seed ), 0.05f ) << "時刻 " << age << " 横 " << x << " 高さ " << y << " 形 " << seed; }
			}
		}
	}
}

TEST( ChaseSmokeTest, 遮り終わる頃には薄れている )
{
	for ( unsigned int seed = 1; seed <= 20; ++seed ) { EXPECT_GT( get_transparency( 0.f, 0.f, 6.f, seed ), 0.5f ) << "形 " << seed; }
}

TEST( ChaseSmokeTest, 煙越しの光は弱まり_煙を通らない光はそのまま )
{
	const Vector center( 0.f, 1.2f, 0.f );
	EXPECT_LT( smoke::get_clearness( Vector( -10.f, 1.2f, 0.f ), Vector( 10.f, 1.2f, 0.f ), center, 2.f ), 0.01f );
	EXPECT_FLOAT_EQ( smoke::get_clearness( Vector( -10.f, 1.2f, 5.f ), Vector( 10.f, 1.2f, 5.f ), center, 2.f ), 1.f );
	EXPECT_FLOAT_EQ( smoke::get_clearness( Vector( -10.f, 1.2f, 0.f ), Vector( -5.f, 1.2f, 0.f ), center, 2.f ), 1.f );
	EXPECT_FLOAT_EQ( smoke::get_clearness( Vector( -10.f, 1.2f, 0.f ), Vector( 10.f, 1.2f, 0.f ), center, 7.f ), 1.f );
}
