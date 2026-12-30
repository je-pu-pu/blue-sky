#include "common.hlsl"

RasterizerState BackgroundRasterizerState
{
	CullMode = Back;
	DepthBias = 8.f;
	SlopeScaledDepthBias = 8.f;
};

float4 ps_ground( COMMON_POS_UV input ) : SV_Target
{
	return model_texture.Sample( texture_sampler, input.TexCoord )  * ObjectColor;
}

TECHNIQUE( ground, vs_common_wvp_pos_norm_uv_to_pos_uv, ps_ground, NoBlend, WriteDepth, BackgroundRasterizerState )
