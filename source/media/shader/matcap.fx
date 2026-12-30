#include "common.hlsl"

/// 球の絵（matcap）を、面の向きで引いて塗る
COMMON_POS_NORM make_matcap( OBJECT_VERTEX v )
{
	COMMON_POS_NORM output;

	output.Position = project_object_vertex( v );
	output.Normal = v.Normal;

	return output;
}

TECHNIQUE_OBJECT( matcap, COMMON_POS_NORM, make_matcap, ps_common_sample_matcap_pos_norm, Blend, WriteDepth, Default )
