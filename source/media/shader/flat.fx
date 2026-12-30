#include "common.hlsl"

COMMON_POS_UV_COLOR vs_flat_common( COMMON_POS_NORM_UV input, matrix world, float4 color )
{
	COMMON_POS_UV_COLOR output;

	output.Position = common_wvp_pos_w( input.Position, world );
	output.TexCoord = input.TexCoord;
	output.Color = color;

	return output;
}

COMMON_POS_UV_COLOR vs_flat( COMMON_POS_NORM_UV input )
{
	return vs_flat_common( input, World, ObjectColor );
}

/**
 * vs_flat の、同じモデルの物体をまとめて描く版（物体ごとの定数を object_instance.hlsl から読む）
 */
COMMON_POS_UV_COLOR vs_flat_object_instanced( COMMON_POS_NORM_UV input, uint instance_id : SV_InstanceID )
{
	const ObjectInstanceData object = get_object_instance( instance_id );

	return vs_flat_common( input, object.World, object.Color );
}

float4 ps_main_wrap_flat( COMMON_POS_UV_COLOR input ) : SV_Target
{
	return model_texture.Sample( wrap_texture_sampler, input.TexCoord );
}

// シェーディングなし・スキニングなし
TECHNIQUE( flat, vs_flat, ps_main_wrap_flat, NoBlend, WriteDepth, Default )

// シェーディングなし・スキニングなし（同じモデルの物体をまとめて描く版。頂点シェーダーのほかは flat と同じ）
TECHNIQUE( flat_object_instanced, vs_flat_object_instanced, ps_main_wrap_flat, NoBlend, WriteDepth, Default )
