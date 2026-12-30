#include "post_effect.hlsl"

/**
 * 何もしないポストエフェクト
 */

float4 ps_post_effect_default( COMMON_POS_UV input ) : SV_Target
{
	return source_texture.Sample( texture_sampler, input.TexCoord );
}

TECHNIQUE( post_effect_default, vs_post_effect, ps_post_effect_default, NoBlend, NoDepthTest, Default )
