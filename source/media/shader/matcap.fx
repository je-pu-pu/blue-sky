#include "common.hlsl"

COMMON_POS_NORM vs_matcap( COMMON_POS_NORM_UV input )
{
	COMMON_POS_NORM output;

	output.Position = common_wvp_pos( input.Position );
	output.Normal = common_w_norm( input.Normal );

	return output;
}

COMMON_POS_NORM vs_matcap_skin( VS_SKIN_INPUT input )
{
	COMMON_POS_NORM output;

	output.Position = common_skinning_pos( input.Position, input.Bone, input.Weight );
	output.Position = common_wvp_pos( output.Position );

	output.Normal = common_skinning_norm( input.Normal, input.Bone, input.Weight );
	output.Normal = common_w_norm( output.Normal );
	
	return output;
}

TECHNIQUE( matcap, vs_matcap, ps_common_sample_matcap_pos_norm, Blend, WriteDepth, Default )

TECHNIQUE( matcap_skin, vs_matcap_skin, ps_common_sample_matcap_pos_norm, Blend, WriteDepth, Default )
