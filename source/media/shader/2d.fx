#include "common.hlsl"

// ----------------------------------------
// for 2D ( debug ウィンドウで使用 )
// 入力レイアウト "2d"（法線なし）はこのテクニックの頂点シェーダーから作る
// ----------------------------------------
COMMON_POS_UV vs_2d( COMMON_2D_INPUT input )
{
	COMMON_POS_UV output;

	output.Position = input.Position;
	output.TexCoord = input.TexCoord;

	return output;
}

float4 ps_2d( COMMON_POS_UV input ) : SV_Target
{
	return model_texture.Sample( texture_sampler, input.TexCoord ) + ObjectColor;
}

TECHNIQUE( main2d, vs_2d, ps_2d, Blend, NoDepthTest, Default )

float4 ps_debug_shadow_map_texture( COMMON_POS_UV input ) : SV_Target
{
	// return model_texture.Sample( texture_sampler, input.TexCoord );

	const float value = model_texture.Sample( texture_sampler, input.TexCoord ).x;

	return float4( value, value, value, 1.f );
}

TECHNIQUE( debug_shadow_map_texture, vs_2d, ps_debug_shadow_map_texture, Blend, NoDepthTest, Default )
