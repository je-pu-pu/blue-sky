#include "tessellation.hlsl"

COMMON_POS_NORM_UV vs_skin_tess_test( VS_SKIN_INPUT input )
{
	COMMON_POS_NORM_UV output;

	output.Position = common_skinning_pos( input.Position, input.Bone, input.Weight );
	output.Position /= output.Position.w; // ウェイトの和が 1 でない頂点では w がウェイトの和になる。通常の描画は透視除算で打ち消されるが、テッセレーションでは位置を補間・射影するので w = 1 にそろえる

	output.Normal = common_skinning_norm( input.Normal, input.Bone, input.Weight );

	output.TexCoord = input.TexCoord;
	
	return output;
}

TESSELLATION_FACTOR hs_constant( InputPatch< COMMON_POS_NORM_UV, 3 > input )
{
	return make_tessellation_factor( TessFactor );
}

[domain("tri")]
[partitioning("fractional_odd")]
[outputtopology("triangle_cw")]
[outputcontrolpoints(3)]
[patchconstantfunc("hs_constant")]
COMMON_POS_NORM_UV hs_phong_tessellation( InputPatch< COMMON_POS_NORM_UV, 3 > patch, uint n : SV_OutputControlPointID )
{
	return patch[ n ];
}

[domain("tri")]
COMMON_POS_NORM_UV ds_phong_tessellation( TESSELLATION_FACTOR input, float3 uvw : SV_DomainLocation, const OutputPatch< COMMON_POS_NORM_UV, 3 > patch )
{
	COMMON_POS_NORM_UV output = interpolate_patch( patch, uvw );

	output.Position = common_wvp_pos( phong_tessellation( patch, uvw, 0.5f ) );
	output.Normal = common_wv_norm( output.Normal );

	return output;
}

TECHNIQUE_TESSELLATION( tess_matcap, vs_pass_through, hs_phong_tessellation, ds_phong_tessellation, ps_common_normal_map_pos_norm_uv, Blend, WriteDepth, Default )

TECHNIQUE_TESSELLATION( tess_matcap_skin, vs_skin_tess_test, hs_phong_tessellation, ds_phong_tessellation, ps_common_sample_matcap_pos_norm_uv, Blend, WriteDepth, Default )
