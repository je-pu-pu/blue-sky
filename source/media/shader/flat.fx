#include "common.hlsl"

/// 陰影なし（画像の色のまま）
COMMON_POS_UV make_flat( OBJECT_VERTEX v )
{
	COMMON_POS_UV output;

	output.Position = project_object_vertex( v );
	output.TexCoord = v.TexCoord;

	return output;
}

float4 ps_flat( COMMON_POS_UV input ) : SV_Target
{
	return model_texture.Sample( wrap_texture_sampler, input.TexCoord );
}

OBJECT_VERTEX_SHADERS( flat, COMMON_POS_UV, make_flat )

TECHNIQUE( flat, vs_flat, ps_flat, NoBlend, WriteDepth, Default )
TECHNIQUE( flat_skin, vs_flat_skin, ps_flat, Blend, WriteDepth, Default )		// 人物の髪などに透ける所があるので、混ぜる
TECHNIQUE( flat_instanced, vs_flat_instanced, ps_flat, NoBlend, WriteDepth, Default )
