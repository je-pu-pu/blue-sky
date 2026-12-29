/**
 * 箱にテクスチャを貼るシェーダーの、同じ模様の箱をまとめて描く版
 *
 * 見た目は box_surface と同じ。World 行列だけを、物体ごとの入れ物（lit_instanced.hlsl の InstanceWorldMatrices）から読む。
 * lit_instanced.hlsl の後に include すること
 */
BOX_SURFACE_PS_INPUT vs_box_surface_instanced( VS_INSTANCED_INPUT input )
{
	COMMON_POS_NORM_UV vertex;
	vertex.Position = input.Position;
	vertex.Normal = input.Normal;
	vertex.TexCoord = input.TexCoord;
	return box_surface_vertex( vertex, InstanceWorldMatrices[ input.InstanceID ].World );
}

technique11 box_surface_instanced
{
	pass main
    {
		SetBlendState( NoBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

        SetVertexShader( CompileShader( vs_4_0, vs_box_surface_instanced() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_box_surface() ) );

		RASTERIZERSTATE = Default;
    }
}
