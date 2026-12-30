/**
 * 物体（紙の質感の影つき・骨・段分けの影）
 */
#include "common.hlsl"

COMMON_POS_NORM_UV make_main( OBJECT_VERTEX v )
{
	COMMON_POS_NORM_UV output;

	output.Position = project_object_vertex( v );
	output.Normal = v.Normal;
	output.TexCoord = v.TexCoord;

	return output;
}

/**
 * 紙の質感テクスチャをサンプリングする
 *
 */
float4 sample_paper_texture( float2 xy )
{
	const float Scale = 0.5f; // 0.75f + DrawingAccent * 0.25f;
			
	const float PaperTextureWidth  = 512.f * Scale;
	const float PaperTextureHeight = 512.f * Scale;

	float2 uv = float2(
		xy.x / ScreenWidth  * ( ScreenWidth  / PaperTextureWidth  ),
		xy.y / ScreenHeight * ( ScreenHeight / PaperTextureHeight )
	);

	// アクセントを加える
	uv += float2( TimeBeat * 0.2f, 0.f );
			
	return paper_texture.Sample( wrap_texture_sampler, uv );
}

float4 ps_with_paper_common( float3 position, float2 uv, float diffuse )
{
	float4 shadow = float4( 1.f, 1.f, 1.f, 1.f );

	{
		// 影
		const float4 shadow_color = ShadowColor;
		shadow = float4( 1.f, 1.f, 1.f, 1.f ) * ( 1.f - shadow_color.a ) + shadow_color * shadow_color.a;
		shadow.a = 1.f;
		
		// 紙の質感を追加する
		if ( true )
		{
			const float3 shadow_paper_color = ( float3 ) ShadowPaperColor;

			float4 paper = sample_paper_texture( float2( position.x + position.z * 0.01f, position.y ) );
			shadow.rgb = shadow_paper_color * ( 1.f - paper.a ) + shadow.rgb * paper.a;
		}

		const float shadow_rate = ( 1.f - diffuse );
		shadow.rgb = float3( 1.f, 1.f, 1.f ) * ( 1.f - shadow_rate ) + shadow.rgb * shadow_rate;
	}

	return model_texture.Sample( wrap_texture_sampler, uv ) * shadow;
}

float4 ps_main_wrap( COMMON_POS_NORM_UV input ) : SV_Target
{
	float diffuse = ( 1.f - ( dot( input.Normal, ( float3 ) Light ) * 0.5f + 0.5f ) );
	return ps_with_paper_common( ( float3 ) input.Position, input.TexCoord, diffuse );
}

PS_SHADOW_INPUT make_with_shadow( OBJECT_VERTEX v )
{
	PS_SHADOW_INPUT output;

	output.Position = project_object_vertex( v );
	output.Normal = v.Normal;
	output.TexCoord = v.TexCoord;

	[unroll]
	for ( int n = 0; n < ShadowMapCascadeLevels; n++ )
	{
		output.ShadowTexCoord[ n ] = common_shadow_texcoord( v.Position, n );
	}

	output.Depth = mul( v.Position, View ).z;

	return output;
}

/**
 * ピクセルシェーダー ( シャドウあり )
 *
 * @param input 入力ピクセル情報
 * @return 出力ピクセル情報
 */
float4 ps_with_shadow( PS_SHADOW_INPUT input ) : SV_Target
{
	const bool is_shadow = common_sample_is_shadow( input.ShadowTexCoord, input.Depth );
	
	float diffuse = common_diffuse( input.Normal );

	if ( is_shadow || diffuse <= 0.5f )
	{
		diffuse *= 0.5f;
	}

	diffuse = max( 0.f, diffuse );

	return ps_with_paper_common( ( float3 ) input.Position, input.TexCoord, diffuse );
}

// 段分けの影なし
TECHNIQUE_OBJECT( main, COMMON_POS_NORM_UV, make_main, ps_main_wrap, Blend, WriteDepth, Default )

// 段分けの影あり
TECHNIQUE_OBJECT( main_with_shadow, PS_SHADOW_INPUT, make_with_shadow, ps_with_shadow, Blend, WriteDepth, Default )
