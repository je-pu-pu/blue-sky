#include "common.hlsl"
#include "instance.hlsl"

/// 光の向きで明るさを変え、拍に合わせて光らせる
COMMON_POS_UV_COLOR make_lit( OBJECT_VERTEX v )
{
	COMMON_POS_UV_COLOR output;

	output.Position = project_object_vertex( v );
	output.TexCoord = v.TexCoord;
	output.Color = dot( -Light.xyz, v.Normal ) * 0.5f + 1.f;

	return output;
}

COMMON_POS_UV_COLOR vs_lit( COMMON_POS_NORM_UV input ) { return make_lit( get_object_vertex( input ) ); }
COMMON_POS_UV_COLOR vs_lit_instanced( VS_INSTANCED_INPUT input ) { return make_lit( get_object_vertex( input ) ); }

float4 ps_lit( COMMON_POS_UV_COLOR input ) : SV_Target
{
	// ビート同期の明るさ (BeatProgress: 1.0 -> 0.0)
	const float beat_brightness = 1.0f + pow( BeatProgress, 0.5f ) * 0.5f;

	float4 color = model_texture.Sample( wrap_texture_sampler, input.TexCoord ) * input.Color;
	color.rgb *= beat_brightness;

	return color;
}

TECHNIQUE( lit, vs_lit, ps_lit, NoBlend, WriteDepth, Default )
TECHNIQUE( lit_instanced, vs_lit_instanced, ps_lit, NoBlend, WriteDepth, Default )
