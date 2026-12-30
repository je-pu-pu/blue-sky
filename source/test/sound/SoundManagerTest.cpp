#include "pch.h"

#include "FakeSound.h"

#include <core/sound/SoundManager.h>
#include <core/sound/SoundEngine.h>
#include <core/sound/SoundBuffer.h>
#include <core/sound/Sound.h>
#include <game/SoundFormat.h>

#include <filesystem>
#include <memory>
#include <vector>

// ---- 音のハンドル : 名前でもハンドルでも引け、読み直し（差し替え）でも番号が変わらず、外すと nullptr になること ----
// 音の出力の機器を使わないよう、偽物のエンジン（バッファをメモリに取るだけ）を渡す。音のファイルは本物（media/sound）を読む

TEST( SoundManagerTest, 同じ名前で別のファイルを読むとハンドルは同じまま新しい音を引け古い音は解放される )
{
	CurrentPathScope current_path_scope;
	FakeSoundBuffer::alive = 0;
	FakeSoundEngine engine;
	core::sound::SoundManager m( & engine );

	core::sound::Sound* a = m.load( "se", "silence" );
	const core::sound::SoundHandle h = m.get_sound_handle( "se" );
	ASSERT_FALSE( h.is_null() );
	EXPECT_EQ( a, m.resolve( h ) );
	EXPECT_EQ( a, m.get_sound( "se" ) );
	EXPECT_EQ( a, m.load( "se", "silence" ) );		// 同じファイルなら使い回す
	EXPECT_EQ( 1, FakeSoundBuffer::alive );

	core::sound::Sound* b = m.load( "se", "fall" );		// 同じ名前で別のファイル（ステージの load_sound と同じ）
	m.flush_releases();								// 古い音の解放はフレームの終わり
	EXPECT_EQ( h, m.get_sound_handle( "se" ) );		// 番号は変わらない
	EXPECT_EQ( b, m.resolve( h ) );
	EXPECT_EQ( b, m.get_sound( "se" ) );
	EXPECT_EQ( std::string( "media/sound/fall.ogg" ), b->get_file_name() );
	EXPECT_EQ( 1, FakeSoundBuffer::alive );			// 古い音は解放された

	m.unload( "se" );
	EXPECT_EQ( b, m.resolve( h ) );					// フレームの終わりまでは引ける
	m.flush_releases();
	EXPECT_EQ( nullptr, m.resolve( h ) );			// 外した後は nullptr
	EXPECT_EQ( nullptr, m.get_sound( "se" ) );
	EXPECT_EQ( 0, FakeSoundBuffer::alive );
}

TEST( SoundManagerTest, 読み直すと同じファイルでも作り直しハンドルは同じまま )
{
	CurrentPathScope current_path_scope;
	FakeSoundBuffer::alive = 0;
	FakeSoundEngine engine;
	core::sound::SoundManager m( & engine );

	core::sound::Sound* first = m.reload( "fin", "silence" );	// 読み込んでいなければ普通に読む
	const core::sound::SoundHandle h = m.get_sound_handle( "fin" );
	EXPECT_EQ( first, m.resolve( h ) );

	const int created = FakeSoundBuffer::created;
	core::sound::Sound* second = m.reload( "fin", "silence" );	// load_sound fin silence 1（replace）と同じ
	m.flush_releases();									// 古い音の解放はフレームの終わり

	EXPECT_EQ( created + 1, FakeSoundBuffer::created );	// 作り直した
	EXPECT_EQ( 1, FakeSoundBuffer::alive );				// 古い音は解放された
	EXPECT_EQ( h, m.get_sound_handle( "fin" ) );
	EXPECT_EQ( second, m.resolve( h ) );

	m.unload_all();
	EXPECT_EQ( nullptr, m.resolve( h ) );
	EXPECT_EQ( 0, FakeSoundBuffer::alive );
}

TEST( SoundManagerTest, グループを外すとそのグループで読んだ音のハンドルは無効になる )
{
	CurrentPathScope current_path_scope;
	FakeSoundBuffer::alive = 0;
	FakeSoundEngine engine;
	core::sound::SoundManager m( & engine );

	m.load( "keep", "silence" );
	const core::sound::SoundHandle keep = m.get_sound_handle( "keep" );

	m.push_group( "stage" );
	m.load( "stage-se", "silence" );
	const core::sound::SoundHandle stage = m.get_sound_handle( "stage-se" );
	m.pop_group();
	m.flush_releases();

	EXPECT_EQ( nullptr, m.resolve( stage ) );
	EXPECT_NE( nullptr, m.resolve( keep ) );
	EXPECT_EQ( 1, FakeSoundBuffer::alive );
	EXPECT_TRUE( m.get_sound_handle( "none" ).is_null() );
	EXPECT_EQ( nullptr, m.resolve( core::sound::SoundHandle() ) );
}

TEST( SoundManagerTest, 3Dの音は種類の届き方で鳴り_届き方が変わると読み直す )
{
	CurrentPathScope path;
	FakeSoundEngine engine;
	core::sound::SoundManager manager( & engine );

	const core::sound::DistanceModel talk{ 3.f, 25.f, 0.3f, true };
	auto* sound = manager.load_3d_sound( "a", "chase-voice-a-calm-1", talk );
	EXPECT_EQ( FakeSoundBuffer::last_model, talk );
	EXPECT_EQ( manager.load_3d_sound( "a", "chase-voice-a-calm-1", talk ), sound );
	EXPECT_NE( manager.load_3d_sound( "a", "chase-voice-a-calm-1" ), sound );
	EXPECT_EQ( FakeSoundBuffer::last_model, core::sound::DistanceModel() );

	// 少しずつ読む長い音（512KB より大きい）にも、位置と届き方が付く
	manager.load_3d_sound( "bell", "chase-bell-great", talk );
	EXPECT_EQ( FakeSoundBuffer::last_model, talk );
}
