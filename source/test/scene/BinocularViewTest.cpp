#include "pch.h"

#include <blue_sky/chase/BinocularView.h>

// 双眼鏡の視界（2 つの丸を合わせた形）

namespace view = blue_sky::binocular_view;

TEST( BinocularViewTest, 視界の端は_どちらかの丸の縁にあり_もう一方の丸の中へは入らない )
{
	for ( int i = 0; i < 360; ++i )
	{
		const float angle = 6.2831853f * i / 360;
		const float x = std::cos( angle ) * view::edge( angle ), y = std::sin( angle ) * view::edge( angle );
		const float left = std::hypot( x + view::spread, y ), right = std::hypot( x - view::spread, y );
		EXPECT_NEAR( view::radius, std::min( left, right ), 1e-4f );
		EXPECT_GE( std::max( left, right ), view::radius - 1e-4f );
	}
}

TEST( BinocularViewTest, 視界は_16_対_9_の画面に収まり_まわりが黒くなる )
{
	EXPECT_LT( view::radius, 0.5f );
	EXPECT_LT( view::spread + view::radius, 0.5f * 16.f / 9.f );
}
