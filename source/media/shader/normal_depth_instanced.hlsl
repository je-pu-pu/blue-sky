/**
 * 法線と深度（main.fx の normal_depth）を、同じ形の物体をまとめて描く版
 *
 * World 行列だけを、物体ごとの入れ物（lit_instanced.hlsl の InstanceWorldMatrices）から読む。
 * lit_instanced.hlsl の後に include すること
 */
PS_NORMAL_DEPTH_INPUT vs_normal_depth_instanced( VS_INSTANCED_INPUT input )
{
	PS_NORMAL_DEPTH_INPUT output;

	const matrix world = InstanceWorldMatrices[ input.InstanceID ].World;
	const float4 view_position = mul( mul( input.Position, world ), View );

	output.Position = mul( view_position, Projection );
	output.Normal = mul( mul( float4( input.Normal, 0.f ), world ), View ).xyz;
	output.Depth = view_position.z;

	return output;
}

technique11 normal_depth_instanced
{
	pass main
	{
		SetBlendState( NoBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( VelocityDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_4_0, vs_normal_depth_instanced() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_normal_depth() ) );

		RASTERIZERSTATE = Default;
	}
}

technique11 normal_depth_write_instanced
{
	pass main
	{
		SetBlendState( NoBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_4_0, vs_normal_depth_instanced() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_normal_depth() ) );

		RASTERIZERSTATE = Default;
	}
}
