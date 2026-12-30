#include "common.hlsl"

// ----------------------------------------
// for debug axis
// ----------------------------------------
COMMON_POS_COLOR vs_debug_axis( COMMON_POS_COLOR input )
{
	input.Position = common_wvp_pos( input.Position );

	return input;
}

float4 ps_debug_axis( COMMON_POS_COLOR input ) : SV_Target
{
	return float4( input.Color.x, input.Color.y, input.Color.z, 1.f );
}

TECHNIQUE( simple_line, vs_debug_axis, ps_debug_axis, Blend, NoDepthTest, Default )
