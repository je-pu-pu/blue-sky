/**
 * 物体の頂点を、世界に置いた形で受け取る
 *
 * 物体の描き方には、ふつうの版・骨で動く版・同じ物をまとめて描く版がある。違うのは「頂点と行列をどこから取るか」だけなので、
 * その違いをここに集める。シェーダーは「世界に置いた頂点から何を作るか」（make）だけを書けば、3 つの版ができる。
 *
 *   COMMON_POS_UV make_flat( OBJECT_VERTEX v ) { ... }
 *   TECHNIQUE_OBJECT( flat, COMMON_POS_UV, make_flat, ps_flat, NoBlend, WriteDepth, Default )
 *     → flat・flat_skin（骨）・flat_instanced（まとめて描く）
 *
 * C++ は、骨のあるモデルには _skin を（Model::get_shader_name）、まとめて描くときには _instanced を（Material）自動で選ぶ
 */
struct OBJECT_VERTEX
{
	float4 Position;	// 世界の座標
	float3 Normal;		// 世界の向き（長さ 1）
	float2 TexCoord;
	float4 Color;		// 物体ごとの色
};

/// 物体の形の中の位置と向きを、行列 world で世界に置く
OBJECT_VERTEX put_object_vertex( float4 position, float3 normal, float2 uv, matrix world, float4 color )
{
	OBJECT_VERTEX v;

	v.Position = common_mul_world( position, world );
	v.Normal = common_w_norm_w( normal, world );
	v.TexCoord = uv;
	v.Color = color;

	return v;
}

/// ふつうの版
OBJECT_VERTEX get_object_vertex( COMMON_POS_NORM_UV input )
{
	return put_object_vertex( input.Position, input.Normal, input.TexCoord, World, ObjectColor );
}

/// 骨で動く版
OBJECT_VERTEX get_object_vertex( VS_SKIN_INPUT input )
{
	return put_object_vertex(
		common_skinning_pos( input.Position, input.Bone, input.Weight ), common_skinning_norm( input.Normal, input.Bone, input.Weight ),
		input.TexCoord, World, ObjectColor );
}

/// まとめて描く版（物体ごとの行列と色を object_instance.hlsl から読む）
OBJECT_VERTEX get_object_vertex( COMMON_POS_NORM_UV input, uint instance_id )
{
	const ObjectInstanceData object = get_object_instance( instance_id );

	return put_object_vertex( input.Position, input.Normal, input.TexCoord, object.World, object.Color );
}

/// 世界の座標を、画面に写す
float4 project_object_vertex( OBJECT_VERTEX v )
{
	return common_vp_pos( v.Position );
}
