#include "pch.h"

#include "ManualContext.h"
#include "../sound/FakeSound.h"

#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/component/SoundComponent.h>
#include <blue_sky/ecs/system/SoundSystem.h>

// ---- 音 : 物体は SoundComponent に頼みごとを書くだけで、SoundSystem が 1 度だけ鳴らすこと ----

using blue_sky::ecs::SoundComponent;
using Action = SoundComponent::Action;

namespace
{

/// 偽物の音の機器（音のファイルは本物）
struct SoundFixture
{
	CurrentPathScope current_path_scope;
	FakeSoundEngine engine;
	core::sound::SoundManager sounds{ & engine };
	ManualContext context;
	core::ecs::EntityManager manager;

	SoundFixture()
	{
		sounds.load( "a", "balloon-1" );
		sounds.load( "b", "balloon-2" );

		context.sound_manager = & sounds;
		manager.add_system< blue_sky::ecs::SoundSystem >( 0, & context );
		FakeSoundBuffer::play_count = 0;
	}

	SoundComponent& create() { return * manager.create_entity()->add_component< SoundComponent >(); }
	bool is_playing( const char* name ) const { return sounds.get_sound( name )->is_playing(); }
};

} // namespace

TEST( SoundSystemTest, 頼んだだけでは鳴らず_更新で_1_度だけ鳴り_頼みごとは空になる )
{
	SoundFixture f;
	auto& s = f.create();

	s.requests.push_back( { Action::PLAY, "a" } );
	EXPECT_FALSE( f.is_playing( "a" ) );

	f.manager.update();
	EXPECT_TRUE( f.is_playing( "a" ) );
	EXPECT_TRUE( s.requests.empty() );

	f.manager.update();
	EXPECT_EQ( FakeSoundBuffer::play_count, 1 );
}

TEST( SoundSystemTest, 頼んだ順に_作った順の物体ごとに行う )
{
	SoundFixture f;
	auto& first = f.create();
	auto& second = f.create();

	// 後の物体の頼みが先に足されても、作った順に行う : 鳴らす → 止める
	second.requests.push_back( { Action::STOP, "a" } );
	first.requests.push_back( { Action::PLAY, "a" } );

	// 1 つの物体の中では足した順 : 止める → 鳴らす
	first.requests.push_back( { Action::STOP, "b" } );
	first.requests.push_back( { Action::PLAY, "b" } );

	f.manager.update();
	EXPECT_FALSE( f.is_playing( "a" ) );
	EXPECT_TRUE( f.is_playing( "b" ) );
}

TEST( SoundSystemTest, 鳴っている間は鳴らし直さない頼み方ができる )
{
	SoundFixture f;
	auto& s = f.create();

	s.requests = { { Action::PLAY, "a", false, false }, { Action::PLAY, "a", false, false } };
	f.manager.update();
	EXPECT_EQ( FakeSoundBuffer::play_count, 1 );

	s.requests = { { Action::PLAY, "a", false, true } };
	f.manager.update();
	EXPECT_EQ( FakeSoundBuffer::play_count, 2 );
}

TEST( SoundSystemTest, 知らない音と音の持ち主が無いときは_何もせず頼みごとを捨てる )
{
	SoundFixture f;
	auto& s = f.create();

	s.requests.push_back( { Action::PLAY, "no-such-sound" } );
	f.manager.update();
	EXPECT_TRUE( s.requests.empty() );

	f.context.sound_manager = nullptr;
	s.requests.push_back( { Action::PLAY, "a" } );
	f.manager.update();
	EXPECT_TRUE( s.requests.empty() );
	EXPECT_EQ( FakeSoundBuffer::play_count, 0 );
}

TEST( SoundSystemTest, 決めた大きさで鳴らせる_位置を動かすだけの頼みでは鳴らない )
{
	SoundFixture f;
	auto* e = f.manager.create_entity();
	e->add_component< SoundComponent >();

	blue_sky::ecs::sound_request::move( e, "a", core::math::Vector( 1.f, 2.f, 3.f ) );
	f.manager.update();
	EXPECT_FALSE( f.is_playing( "a" ) );
	EXPECT_FLOAT_EQ( FakeSoundBuffer::last_position.y(), 2.f );

	blue_sky::ecs::sound_request::play_at_volume( e, "a", 0.25f );
	blue_sky::ecs::sound_request::play_at( e, "b", core::math::Vector( 4.f, 5.f, 6.f ), true );
	f.manager.update();
	EXPECT_FLOAT_EQ( FakeSoundBuffer::last_position.y(), 5.f );
	EXPECT_TRUE( f.is_playing( "a" ) );
	EXPECT_FLOAT_EQ( f.sounds.get_sound( "a" )->get_volume(), 0.25f );
	EXPECT_TRUE( f.is_playing( "b" ) );
}

TEST( SoundSystemTest, 鳴っている間だけこもりを当て_鳴り終わったら忘れる )
{
	SoundFixture f;
	auto& s = f.create();
	s.muffles.push_back( { "a" } );
	s.muffles.back().amount = 0.6f;
	s.requests.push_back( { Action::PLAY, "a" } );
	f.manager.update();
	EXPECT_FLOAT_EQ( FakeSoundBuffer::last_muffle, 0.6f );
	ASSERT_EQ( s.muffles.size(), 1u );

	s.muffles.back().amount = 0.2f;
	f.manager.update();
	EXPECT_FLOAT_EQ( FakeSoundBuffer::last_muffle, 0.2f ) << "頼みごとが無くても、当て続ける";

	s.requests.push_back( { Action::STOP, "a" } );
	f.manager.update();
	EXPECT_TRUE( s.muffles.empty() );

	s.requests.push_back( { Action::PLAY, "a" } );
	f.manager.update();
	EXPECT_FLOAT_EQ( FakeSoundBuffer::last_muffle, 0.f ) << "前のこもりを引きずらない";
}
