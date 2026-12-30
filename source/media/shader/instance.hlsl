/**
 * 同じ形の物を、変換の行列だけを変えてまとめて描く（core::graphics::InstanceBuffer）
 */
// インスタンスごとのワールド行列を格納する構造体
struct InstanceData
{
	row_major matrix World;
};

// インスタンスごとのワールド行列を格納するStructuredBuffer
StructuredBuffer<InstanceData> InstanceWorldMatrices : register( t10 );

/**
 * インスタンシング対応の頂点シェーダー入力
 */
struct VS_INSTANCED_INPUT
{
	float4 Position : SV_POSITION;	// 入力レイアウト "main" と同じ名前（違うと、Direct3D の検査機能が描くたびに誤りを出す）
	float3 Normal   : NORMAL0;
	float2 TexCoord : TEXCOORD0;
	uint InstanceID : SV_InstanceID;
};

/// 世界に置いた頂点（行列だけを、物体ごとの入れ物から読む。色は、まとめの中で同じ）
OBJECT_VERTEX get_object_vertex( VS_INSTANCED_INPUT input )
{
	return put_object_vertex( input.Position, input.Normal, input.TexCoord, InstanceWorldMatrices[ input.InstanceID ].World, ObjectColor );
}
