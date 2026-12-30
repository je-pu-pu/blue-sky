#include "common.hlsl"

struct PS_FADER_INPUT
{
	float4 Position : SV_POSITION;
};

PS_FADER_INPUT vs_fader( COMMON_2D_INPUT input )
{
	PS_FADER_INPUT output;

	output.Position = input.Position;

	return output;
}

float4 ps_fader( PS_FADER_INPUT input ) : SV_Target
{
	return ObjectColor;
}

TECHNIQUE( fader, vs_fader, ps_fader, Blend, NoDepthTest, Default )
