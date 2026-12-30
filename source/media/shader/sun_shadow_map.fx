#include "common.hlsl"
#include "instance.hlsl"

/**
 * 太陽の影の絵を描く（core/ecs/system/SunShadowSystem。奥行きだけ）
 *
 * 物体ごとの入れ物には、世界の行列でなく、物体 → 絵の行列が入っている
 */
float4 vs_sun_shadow( VS_INSTANCED_INPUT input ) : SV_POSITION
{
	return mul( input.Position, InstanceWorldMatrices[ input.InstanceID ].World );
}

RasterizerState SunShadow
{
	CullMode = NONE;
	DepthBias = 2;
	SlopeScaledDepthBias = 2.f;
};

TECHNIQUE_DEPTH( sun_shadow, vs_sun_shadow, WriteDepth, SunShadow )
