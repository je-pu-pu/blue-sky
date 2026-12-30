#include "common.hlsl"

// ----------------------------------------
// for Bullet debug
// ----------------------------------------
COMMON_POS_COLOR vs_debug_bullet( COMMON_POS_COLOR input )
{
	COMMON_POS_COLOR output;

	output.Position = common_vp_pos( input.Position );
	output.Color = input.Color;

	return output;
}

float4 ps_debug_bullet( COMMON_POS_COLOR input ) : SV_Target
{
	return float4( input.Color.x, input.Color.y, input.Color.z, 0.75f );
}

TECHNIQUE( bullet, vs_debug_bullet, ps_debug_bullet, Blend, WriteDepth, Default )
