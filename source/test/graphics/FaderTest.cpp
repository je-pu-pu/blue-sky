#include "pch.h"

// 画面のフェード（blue_sky::Fader）のテスト。
// 描画から切り離してゲームの側に移したので、描かずに状態だけを確かめる（描くのは GraphicsManager::render_screen_color）

#include <blue_sky/Fader.h>

using blue_sky::Fader;
using blue_sky::Color;

/// fade_out・fade_in は速さの分だけ進み、端に着いたら true を返して端で止まる
TEST( FaderTest, フェードは速さの分だけ進み端で止まる )
{
	Fader fader;
	EXPECT_TRUE( fader.is_full_in() );

	EXPECT_FALSE( fader.fade_out( 0.5f ) );
	EXPECT_FLOAT_EQ( fader.get_color().a(), 0.5f );

	EXPECT_TRUE( fader.fade_out( 0.5f ) );
	EXPECT_TRUE( fader.is_full_out() );
	EXPECT_FLOAT_EQ( fader.get_color().a(), 1.f );

	// 端を越えない
	EXPECT_TRUE( fader.fade_out( 0.5f ) );
	EXPECT_FLOAT_EQ( fader.get_color().a(), 1.f );

	EXPECT_FALSE( fader.fade_in( 0.25f ) );
	EXPECT_FLOAT_EQ( fader.get_color().a(), 0.75f );

	fader.full_in();
	EXPECT_TRUE( fader.is_full_in() );
	EXPECT_FLOAT_EQ( fader.get_color().a(), 0.f );
}

/// set_color は色を替えても、今の不透明度（フェードの進み）は保つ。不透明度の上限は色の a
TEST( FaderTest, 色を替えても今の不透明度は保つ )
{
	Fader fader;
	fader.full_out();

	fader.set_color( Color( 1.f, 0.f, 0.f, 0.8f ) );
	EXPECT_FLOAT_EQ( fader.get_color().r(), 1.f );
	EXPECT_FLOAT_EQ( fader.get_color().g(), 0.f );
	EXPECT_FLOAT_EQ( fader.get_color().a(), 1.f );	// 替える前の不透明度のまま

	fader.fade_out( 0.1f );							// 次に進めたときに、色の a を上限にする
	EXPECT_FLOAT_EQ( fader.get_color().a(), 0.8f );
}

/// start_fade_in・start_fade_out は向きと速さを決めるだけで、進めるのは update
TEST( FaderTest, 向きと速さを決めてupdateで進める )
{
	Fader fader;

	fader.start_fade_out( 0.25f );
	EXPECT_TRUE( fader.is_full_in() );				// 決めただけでは進まない

	for ( int i = 0; i < 4; ++i )
	{
		fader.update();
	}
	EXPECT_TRUE( fader.is_full_out() );

	fader.start_fade_in( 1.f );
	fader.update();
	EXPECT_TRUE( fader.is_full_in() );
}
