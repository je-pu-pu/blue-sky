#include "pch.h"

#include <blue_sky/graphics/BoxVisibility.h>

using namespace blue_sky;
using graphics::ModelBox;
using graphics::is_box_visible;

namespace
{

/// 縦横 90 度の視野で、原点から +z を見る。箱は center を中心に、半分の大きさ half
bool is_visible( const Vector& center, const Vector& half, float margin = 1.f )
{
	return is_box_visible( ModelBox{ Vector( 0.f, 0.f, 0.f ), half }, Matrix().set_translation( center ), 1.f, 1.f, margin );
}

} // namespace

TEST( BoxVisibilityTest, 正面は見え_後ろと画面の外は省く )
{
	const Vector half( 1.f, 1.f, 1.f );
	EXPECT_TRUE(  is_visible( Vector( 0.f, 0.f, 10.f ), half ) );
	EXPECT_FALSE( is_visible( Vector( 0.f, 0.f, -10.f ), half ) );
	EXPECT_FALSE( is_visible( Vector( 15.f, 0.f, 10.f ), half ) );
	EXPECT_FALSE( is_visible( Vector( -15.f, 0.f, 10.f ), half ) );
	EXPECT_FALSE( is_visible( Vector( 0.f, 15.f, 10.f ), half ) );
	EXPECT_FALSE( is_visible( Vector( 0.f, -15.f, 10.f ), half ) );
}

TEST( BoxVisibilityTest, 端にかかる物と_自分を囲む物は省かない )
{
	EXPECT_TRUE( is_visible( Vector( 10.5f, 0.f, 10.f ), Vector( 1.f, 1.f, 1.f ) ) );
	EXPECT_TRUE( is_visible( Vector( 0.f, 0.f, 0.f ), Vector( 50.f, 50.f, 50.f ) ) );
	EXPECT_TRUE( is_visible( Vector( 0.f, -2.f, 0.f ), Vector( 50.f, 0.5f, 50.f ) ) );    // 足元に広がる床
	EXPECT_TRUE( is_visible( Vector( 40.f, 0.f, 10.f ), Vector( 31.f, 0.1f, 0.1f ) ) );    // 画面の外から伸びてくる、長い物
}

TEST( BoxVisibilityTest, 広げた分だけ_外の物も残す )
{
	EXPECT_FALSE( is_visible( Vector( 13.f, 0.f, 10.f ), Vector( 1.f, 1.f, 1.f ) ) );
	EXPECT_TRUE(  is_visible( Vector( 13.f, 0.f, 10.f ), Vector( 1.f, 1.f, 1.f ), 1.5f ) );
}
