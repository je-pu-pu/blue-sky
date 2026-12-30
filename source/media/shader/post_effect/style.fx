#include "style.hlsl"

float4 ps_post_effect_style( COMMON_POS_UV input ) : SV_Target
{
	const float2 px = input.Position.xy;
	const float2 seed = style_boil_seed();

	float3 c;

	if ( StyleMode < 0.5f )
	{
		c = style_pencil( px, seed );
	}
	else if ( StyleMode < 1.5f )
	{
		c = style_ink( px, seed );
	}
	else if ( StyleMode < 2.5f )
	{
		c = style_watercolor( px, seed );
	}
	else if ( StyleMode < 3.5f )
	{
		c = style_paint( px, seed );
	}
	else
	{
		c = style_focus( px, seed );
	}

	return float4( c, 1.f );
}

TECHNIQUE( post_effect_style, vs_post_effect, ps_post_effect_style, NoBlend, NoDepthTest, Default )
