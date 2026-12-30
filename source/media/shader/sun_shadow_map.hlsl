/**
 * 太陽の影の絵を描く（core/ecs/system/SunShadowSystem。奥行きだけ）
 *
 * 物体ごとの入れ物には、世界の行列でなく、物体 → 絵の行列が入っている。lit_instanced.hlsl の後に include すること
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

technique11 sun_shadow
{
	pass main
	{
		SetBlendState( NoBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_4_0, vs_sun_shadow() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( NULL );

		RASTERIZERSTATE = SunShadow;
	}
}
