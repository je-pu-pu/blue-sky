#include "common.hlsl"
#include "instance.hlsl"

/**
 * シェーディングありの頂点シェーダー
 */
COMMON_POS_UV_COLOR vs_lit( COMMON_POS_NORM_UV input )
{
	COMMON_POS_UV_COLOR output;

	output.Position = common_wvp_pos( input.Position );
	output.TexCoord = input.TexCoord;
	output.Color = dot( -Light.xyz, common_w_norm( input.Normal ) ) * 0.5f + 1.f;

	return output;
}

/**
 * シェーディングありのピクセルシェーダー
 */
float4 ps_lit( COMMON_POS_UV_COLOR input ) : SV_Target
{
	// ビート同期の明るさ (BeatProgress: 1.0 -> 0.0)
	float beatBrightness = 1.0f + pow( BeatProgress, 0.5f ) * 0.5f;

	float4 color = model_texture.Sample( wrap_texture_sampler, input.TexCoord ) * input.Color;
	color.rgb *= beatBrightness;

	return color;
}

// シェーディングあり・スキニングなし
TECHNIQUE( lit, vs_lit, ps_lit, NoBlend, WriteDepth, Default )

/**
 * インスタンシング対応のシェーディングありの頂点シェーダー
 */
COMMON_POS_UV_COLOR vs_lit_instanced( VS_INSTANCED_INPUT input )
{
	COMMON_POS_UV_COLOR output;

	// インスタンスごとのワールド行列を取得
	matrix instanceWorld = InstanceWorldMatrices[ input.InstanceID ].World;

	// WVP 変換
	float4 worldPos = mul( input.Position, instanceWorld );
	float4 viewPos = mul( worldPos, View );
	output.Position = mul( viewPos, Projection );

	output.TexCoord = input.TexCoord;

	// 法線をワールド座標系に変換してライティング計算
	const float3 worldNormal = common_w_norm_w( input.Normal, instanceWorld );
	output.Color = dot( -Light.xyz, worldNormal ) * 0.5f + 1.f;

	return output;
}

/**
 * インスタンシング対応のシェーディングありのピクセルシェーダー
 */
float4 ps_lit_instanced( COMMON_POS_UV_COLOR input ) : SV_Target
{
	// ビート同期の明るさ (BeatProgress: 1.0 -> 0.0)
	float beatBrightness = 1.0f + pow( BeatProgress, 0.5f ) * 0.5f;

	float4 color = model_texture.Sample( wrap_texture_sampler, input.TexCoord ) * input.Color;
	color.rgb *= beatBrightness;

	return color;
}

// シェーディングあり・インスタンシング
TECHNIQUE( lit_instanced, vs_lit_instanced, ps_lit_instanced, NoBlend, WriteDepth, Default )
