#include "common.hlsl"
#include "instance.hlsl"

/**
 * 法線と深度を書き出す（手描き風の表現の実験。post_effect/style.hlsl が読む）
 *
 * rgb : ビュー空間の法線（正規化済み）、a : ビュー空間の深度（カメラからの距離。何も描いていない所は 0）
 * メインのパスの深度を使い回す（VelocityDepth : 深度を書かず、LESS_EQUAL で比べる）
 */
struct PS_NORMAL_DEPTH_INPUT
{
	float4 Position : SV_POSITION;
	float3 Normal   : TEXCOORD0;
	float  Depth    : TEXCOORD1;
};

PS_NORMAL_DEPTH_INPUT make_normal_depth( OBJECT_VERTEX v )
{
	const float4 view_position = mul( v.Position, View );

	PS_NORMAL_DEPTH_INPUT output;

	output.Position = mul( view_position, Projection );
	output.Normal = common_v_norm( v.Normal );
	output.Depth = view_position.z;

	return output;
}

PS_NORMAL_DEPTH_INPUT vs_normal_depth( COMMON_POS_NORM_UV input ) { return make_normal_depth( get_object_vertex( input ) ); }
PS_NORMAL_DEPTH_INPUT vs_normal_depth_instanced( VS_INSTANCED_INPUT input ) { return make_normal_depth( get_object_vertex( input ) ); }

/// 骨で動く物。深度を負で書き、印にする（筆のデータを持たないので、stroke.fx の下塗りが細かく描く。ほかは絶対値で読む）
PS_NORMAL_DEPTH_INPUT vs_normal_depth_skin( VS_SKIN_INPUT input )
{
	PS_NORMAL_DEPTH_INPUT output = make_normal_depth( get_object_vertex( input ) );
	output.Depth = -output.Depth;

	return output;
}

float4 ps_normal_depth( PS_NORMAL_DEPTH_INPUT input ) : SV_Target
{
	return float4( normalize( input.Normal ), input.Depth );
}

TECHNIQUE( normal_depth, vs_normal_depth, ps_normal_depth, NoBlend, VelocityDepth, Default )
TECHNIQUE( normal_depth_skin, vs_normal_depth_skin, ps_normal_depth, NoBlend, VelocityDepth, Default )
TECHNIQUE( normal_depth_instanced, vs_normal_depth_instanced, ps_normal_depth, NoBlend, VelocityDepth, Default )

/// 同じものを、深度も書きながら描く（筆を 1 本ずつ描いた後に、物体の深度へ戻す）
TECHNIQUE( normal_depth_write, vs_normal_depth, ps_normal_depth, NoBlend, WriteDepth, Default )
TECHNIQUE( normal_depth_write_instanced, vs_normal_depth_instanced, ps_normal_depth, NoBlend, WriteDepth, Default )
