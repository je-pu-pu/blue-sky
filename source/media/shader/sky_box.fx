#include "common.hlsl"

DepthStencilState SkyBoxDepthStencilState
{
	DepthWriteMask = ALL;
	DepthFunc = LESS_EQUAL;
};

struct PS_SKY_BOX_OUTPUT
{
	float4 Color : SV_Target;
	float Depth  : SV_Depth;
};

PS_SKY_BOX_OUTPUT ps_sky_box( COMMON_POS_UV input )
{
	PS_SKY_BOX_OUTPUT output;

	output.Color = model_texture.Sample( texture_sampler, input.TexCoord ); // * ObjectColor;
	output.Depth = 1;

	return output;
}

// ----------------------------------------
// for SkyBox
// ----------------------------------------
TECHNIQUE( sky_box, vs_common_wvp_pos_norm_uv_to_pos_uv, ps_sky_box, NoBlend, SkyBoxDepthStencilState, Default )
