#include "common.hlsl"

/// 影の絵を描く（奥行きだけ）
COMMON_POS make_shadow_map( OBJECT_VERTEX v )
{
	COMMON_POS output;

	output.Position = mul( v.Position, ShadowViewProjection[ 0 ] );

	return output;
}

OBJECT_VERTEX_SHADERS( shadow_map, COMMON_POS, make_shadow_map )

TECHNIQUE_DEPTH( shadow_map, vs_shadow_map, WriteDepth, Shadow )
TECHNIQUE_DEPTH( shadow_map_skin, vs_shadow_map_skin, WriteDepth, Shadow )
TECHNIQUE_DEPTH( shadow_map_instanced, vs_shadow_map_instanced, WriteDepth, Shadow )

/// 線の影（頂点の並びが違うので、別に書く）。線は太らせず、1 画素の幅で描く
float4 vs_shadow_map_line_instanced( COMMON_POS_COLOR input, uint instance_id : SV_InstanceID ) : SV_POSITION
{
	return mul( common_mul_world( input.Position, get_object_instance( instance_id ).World ), ShadowViewProjection[ 0 ] );
}

TECHNIQUE_DEPTH( shadow_map_line_instanced, vs_shadow_map_line_instanced, WriteDepth, Shadow )
