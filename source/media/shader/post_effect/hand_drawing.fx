#include "post_effect.hlsl"

cbuffer Material : register( b10 )
{
	float uv_factor = 20.f;			// UV 係数	( default : 20.f )
	float time_factor = 10.f;		// 時間係数	( default : 10.f )
	float gain1 = 0.001f;			// 振幅 1	( default : 0.001f )
	float gain2 = 0.0005f;			// 振幅 2	( default : 0.0005f )
	float gain3 = 0.00025f;			// 振幅 3	( default : 0.00025f )
};

/**
 * 手描き風変換ポストエフェクト
 */

float4 ps_post_effect_hand_drawing( COMMON_POS_UV input ) : SV_Target
{
	const float2 uv = input.TexCoord * uv_factor + Time * time_factor;

	float2 offset = float2(
		sin( uv.y ) * gain1 + sin( uv.y * 2.3 ) * gain2 + sin( uv.y * 5.9 ) * gain3,
		sin( uv.x ) * gain1 + sin( uv.x * 2.5 ) * gain2 + sin( uv.x * 6.2 ) * gain3
	);

	return source_texture.Sample( texture_sampler, input.TexCoord + offset );
}

TECHNIQUE( post_effect_hand_drawing, vs_post_effect, ps_post_effect_hand_drawing, NoBlend, NoDepthTest, Default )
