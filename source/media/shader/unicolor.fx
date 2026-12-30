#include "common.hlsl"

cbuffer UnicolorConstantBuffer : register( b10 )
{
	float4 UnicolorObjectColor;
};

float4 ps_unicolor( COMMON_POS input ) : SV_Target
{
	 return UnicolorObjectColor;
}

TECHNIQUE( unicolor, vs_common_wvp_pos_norm_uv_to_pos, ps_unicolor, Blend, WriteDepth, Default )

// 単色 ＋ 面ごとの陰影（法線ライティング）。ビル等の塗りつぶしに使う。
COMMON_POS_UV_COLOR vs_lit_unicolor( COMMON_POS_NORM_UV input )
{
	COMMON_POS_UV_COLOR output;

	output.Position = common_wvp_pos( input.Position );
	output.TexCoord = input.TexCoord;
	output.Color = dot( -Light.xyz, common_w_norm( input.Normal ) ) * 0.5f + 0.75f; // 面の向きで陰影（0.25..1.25）

	return output;
}

float4 ps_lit_unicolor( COMMON_POS_UV_COLOR input ) : SV_Target
{
	float4 c = UnicolorObjectColor;
	c.rgb *= input.Color.rgb; // 単色 × 陰影
	return c;
}

TECHNIQUE( lit_unicolor, vs_lit_unicolor, ps_lit_unicolor, NoBlend, WriteDepth, Default )
