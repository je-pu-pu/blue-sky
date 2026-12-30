#include "post_effect.hlsl"

/**
 * 画面を一定の間隔で歪めるポストエフェクトシェーダー
 */

Texture2D noise_texture : register( t1 );

cbuffer Material : register( b10 )
{
	int seed;			// ランダムシード
	float gain = 0.1f;			// 振幅
	float offset;		// オフセット
	float size = 5.f;			// 細かさ
	float speed = 5.f;		// 切り替えスピード
};

float random( float2 texCoord, int n )
{
    return frac(sin(dot(texCoord.xy, float2(12.9898, 78.233)) + n) * 43758.5453);
}

/**
 * 変換ポストエフェクト
 */
float4 ps_post_effect_noise( COMMON_POS_UV input ) : SV_Target
{
	// return source_texture.Sample( texture_sampler, input.TexCoord );
	
	float2 uv = input.TexCoord + noise_texture.Sample( wrap_texture_sampler, input.TexCoord / size + floor( offset * speed ) / speed * 0.1f ).xw * gain;

	return source_texture.Sample( texture_sampler, uv );
	

	float4 c1 = source_texture.Sample( texture_sampler, input.TexCoord + random( input.TexCoord, seed + 0 ) * gain );
	float4 c2 = source_texture.Sample( texture_sampler, input.TexCoord + random( input.TexCoord, seed + 1 ) * gain );
	float4 c3 = source_texture.Sample( texture_sampler, input.TexCoord + random( input.TexCoord, seed + 2 ) * gain );
	float4 c4 = source_texture.Sample( texture_sampler, input.TexCoord + random( input.TexCoord, seed + 3 ) * gain );

	// return ( c1 + c2 + c3 + c4 ) / 4.f;
	
	return float4( c1.r, c2.g, c3.b, 1.f );
}

TECHNIQUE( post_effect_noise, vs_post_effect, ps_post_effect_noise, NoBlend, NoDepthTest, Default )
