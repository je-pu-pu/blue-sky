/**
 * 太陽の影
 *
 * 太陽から見た奥行きの絵を 2 枚読む（描くのは core/ecs/system/SunShadowSystem）。
 * 近くの絵は見ている所のまわりを細かく、全体の絵はステージの動かない物だけを写している。
 * SunShadowSystem の無いシーンでは定数が 0 なので、影は出ない
 */
cbuffer SunShadowConstantBuffer : register( b11 )
{
	row_major matrix SunShadowNear;		// 世界 → 近くの絵
	row_major matrix SunShadowWhole;	// 世界 → 全体の絵
	float2 SunShadowNearTexel;			// 1 画素の幅　x : 絵の上　y : 世界 (m)
	float2 SunShadowWholeTexel;
};

Texture2D sun_shadow_near_texture  : register( t8 );
Texture2D sun_shadow_whole_texture : register( t9 );

SamplerComparisonState sun_shadow_sampler
{
	Filter = COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
	AddressU = BORDER;
	AddressV = BORDER;
	BorderColor = float4( 1.f, 1.f, 1.f, 1.f );		// 絵の外は日なた
	ComparisonFunc = LESS_EQUAL;
};

/// 1 枚の絵で、日の当たる割合を調べる。縁は 4 画素ほどの幅で、なめらかにぼける
float sun_shadow_sample( Texture2D map, matrix view_projection, float2 texel, float3 world, float3 normal )
{
	// 面の外へ少し浮かせて調べる（自分の面が、自分に影を落とさないように）
	const float3 p = common_mul_world( float4( world + normal * texel.y * 1.5f, 1.f ), view_projection ).xyz;
	const float2 uv = p.xy * float2( 0.5f, -0.5f ) + 0.5f;

	float light = 0.f;
	[unroll] for ( int y = -1; y <= 1; ++y )
	{
		[unroll] for ( int x = -1; x <= 1; ++x )
		{
			const float weight = ( 2 - abs( x ) ) * ( 2 - abs( y ) ) / 16.f;    // 真ん中ほど重く（合計 1）
			light += map.SampleCmpLevelZero( sun_shadow_sampler, uv + float2( x, y ) * texel.x, p.z ) * weight;
		}
	}

	return light;
}

/// 日の当たる割合（0 : 陰　1 : 日なた）
float sun_light( float3 world, float3 normal )
{
	float light = 1.f;

	[branch] if ( SunShadowNearTexel.x > 0.f )
	{
		// 近くの絵の端で、全体の絵へなめらかに移る
		const float2 p = abs( common_mul_world( float4( world, 1.f ), SunShadowNear ).xy );
		const float to_whole = smoothstep( 0.9f, 0.99f, max( p.x, p.y ) );

		[branch] if ( to_whole < 1.f )
		{
			light = sun_shadow_sample( sun_shadow_near_texture, SunShadowNear, SunShadowNearTexel, world, normal );
		}
		[branch] if ( to_whole > 0.f )
		{
			light = lerp( light, sun_shadow_sample( sun_shadow_whole_texture, SunShadowWhole, SunShadowWholeTexel, world, normal ), to_whole );
		}
	}

	return light;
}
