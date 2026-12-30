#include "common.hlsl"
#include "instance.hlsl"

/**
 * 法線と深度を書き出す（手描き風の表現の実験。post_effect/style.hlsl が読む）
 *
 * rgb : ビュー空間の法線（正規化済み）、a : ビュー空間の深度（カメラからの距離。何も描いていない所は 0）
 * メインのパスの深度を使い回す（VelocityDepth : 深度を書かず、LESS_EQUAL で比べる）。スキンメッシュは未対応
 */
struct PS_NORMAL_DEPTH_INPUT
{
	float4 Position : SV_POSITION;
	float3 Normal   : TEXCOORD0;
	float  Depth    : TEXCOORD1;
};

PS_NORMAL_DEPTH_INPUT vs_normal_depth( COMMON_POS_NORM_UV input )
{
	PS_NORMAL_DEPTH_INPUT output;

	const float4 view_position = mul( mul( input.Position, World ), View );

	output.Position = mul( view_position, Projection );
	output.Normal = mul( mul( float4( input.Normal, 0.f ), World ), View ).xyz;
	output.Depth = view_position.z;

	return output;
}

float4 ps_normal_depth( PS_NORMAL_DEPTH_INPUT input ) : SV_Target
{
	return float4( normalize( input.Normal ), input.Depth );
}

/// 骨で動く物。深度を負で書き、印にする（筆のデータを持たないので、stroke.fx の下塗りが細かく描く。ほかは絶対値で読む）
PS_NORMAL_DEPTH_INPUT vs_normal_depth_skin( VS_SKIN_INPUT input )
{
	PS_NORMAL_DEPTH_INPUT output;

	const float4 view_position = mul( mul( common_skinning_pos( input.Position, input.Bone, input.Weight ), World ), View );

	output.Position = mul( view_position, Projection );
	output.Normal = mul( mul( float4( common_skinning_norm( input.Normal, input.Bone, input.Weight ), 0.f ), World ), View ).xyz;
	output.Depth = -view_position.z;

	return output;
}

TECHNIQUE( normal_depth_skin, vs_normal_depth_skin, ps_normal_depth, NoBlend, VelocityDepth, Default )

TECHNIQUE( normal_depth, vs_normal_depth, ps_normal_depth, NoBlend, VelocityDepth, Default )

/// 同じものを、深度も書きながら描く（筆を 1 本ずつ描いた後に、物体の深度へ戻す）
TECHNIQUE( normal_depth_write, vs_normal_depth, ps_normal_depth, NoBlend, WriteDepth, Default )



/**
 * 法線と深度（normal_depth）を、同じ形の物体をまとめて描く版
 *
 * World 行列だけを、物体ごとの入れ物（instance.hlsl の InstanceWorldMatrices）から読む。
 */
PS_NORMAL_DEPTH_INPUT vs_normal_depth_instanced( VS_INSTANCED_INPUT input )
{
	PS_NORMAL_DEPTH_INPUT output;

	const matrix world = InstanceWorldMatrices[ input.InstanceID ].World;
	const float4 view_position = mul( mul( input.Position, world ), View );

	output.Position = mul( view_position, Projection );
	output.Normal = mul( mul( float4( input.Normal, 0.f ), world ), View ).xyz;
	output.Depth = view_position.z;

	return output;
}

TECHNIQUE( normal_depth_instanced, vs_normal_depth_instanced, ps_normal_depth, NoBlend, VelocityDepth, Default )

TECHNIQUE( normal_depth_write_instanced, vs_normal_depth_instanced, ps_normal_depth, NoBlend, WriteDepth, Default )
