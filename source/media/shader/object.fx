/**
 * 物体（紙の質感の影つき・骨・段分けの影）
 */
#include "common.hlsl"

PS_INPUT vs_main( COMMON_POS_NORM_UV input, uint vertex_id : SV_VertexID )
{
	PS_INPUT output;

	output.Position = common_wvp_pos( input.Position );
	output.Normal = common_w_norm( input.Normal );
	output.TexCoord = input.TexCoord;
	output.Color = ObjectColor;

	return output;
}

PS_INPUT vs_skin( VS_SKIN_INPUT input )
{
	PS_INPUT output;

	output.Position = common_skinning_pos( input.Position, input.Bone, input.Weight );
	output.Position = common_wvp_pos( output.Position );

	output.Normal = common_skinning_norm( input.Normal, input.Bone, input.Weight );
	output.Normal = common_w_norm( output.Normal );
	
	output.TexCoord = input.TexCoord;

	output.Color = ObjectColor;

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

float4 ps_main_wrap( PS_INPUT input ) : SV_Target
{
	float diffuse = ( 1.f - ( dot( input.Normal, ( float3 ) Light ) * 0.5f + 0.5f ) );
	return ps_with_paper_common( ( float3 ) input.Position, input.TexCoord, diffuse );
}

/**
 * 陰影なし、スキニングあり、影なしのシェーダー
 */
float4 ps_skin_wrap_flat( PS_INPUT input ) : SV_Target
{
	return model_texture.Sample( wrap_texture_sampler, input.TexCoord );
}

/**
 * スキニングなし・シャドウありの頂点シェーダー
 *
 * @param input 入力頂点情報
 * @return 出力頂点情報
 */
PS_SHADOW_INPUT vs_with_shadow_common( COMMON_POS_NORM_UV input, matrix world )
{
	PS_SHADOW_INPUT output;

	output.Position = common_wvp_pos_w( input.Position, world );
	output.Normal = common_w_norm_w( input.Normal, world );
	output.TexCoord = input.TexCoord;

	[unroll]
	for ( int n = 0; n < ShadowMapCascadeLevels; n++ )
	{
		output.ShadowTexCoord[ n ] = common_shadow_texcoord_w( input.Position, n, world );
	}

	output.Depth = common_wv_pos_w( input.Position, world ).z;

	return output;
}

PS_SHADOW_INPUT vs_with_shadow( COMMON_POS_NORM_UV input )
{
	return vs_with_shadow_common( input, World );
}

/**
 * スキニングなし・シャドウありの頂点シェーダー（同じモデルの物体をまとめて描く版。物体ごとの定数を object_instance.hlsl から読む）
 */
PS_SHADOW_INPUT vs_with_shadow_instanced( COMMON_POS_NORM_UV input, uint instance_id : SV_InstanceID )
{
	return vs_with_shadow_common( input, get_object_instance( instance_id ).World );
}

/**
 * スキニングあり・シャドウありの頂点シェーダー 
 *
 * @param input 入力頂点情報
 * @return 出力頂点情報
 */
PS_SHADOW_INPUT vs_skin_with_shadow( VS_SKIN_INPUT input )
{
	PS_SHADOW_INPUT output;

	output.Position = common_skinning_pos( input.Position, input.Bone, input.Weight );
	output.Position = common_wvp_pos( output.Position );
	
	output.Normal = common_skinning_norm( input.Normal, input.Bone, input.Weight );
	output.Normal = common_w_norm( output.Normal );
	
	output.TexCoord = input.TexCoord;
	
	[unroll]
	for ( int n = 0; n < ShadowMapCascadeLevels; n++ )
	{
		output.ShadowTexCoord[ n ] = common_skinning_pos( input.Position, input.Bone, input.Weight );
		output.ShadowTexCoord[ n ] = common_shadow_texcoord( output.ShadowTexCoord[ n ], n );
	}

	output.Depth = common_wv_pos( common_skinning_pos( input.Position, input.Bone, input.Weight ) ).z;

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

/**
 * テクニックの名前を以下の規則に揃えたいときは、C++ とスクリプトで使っている名前も合わせて変える
 *
 * 1. 陰影を付ける場合は "shade", 付けない場合は "flat"
 * 2. スキニングを行う場合は"_skin" を付加
 * 3. 影を付ける場合は "_shadow" を付加
 *
 */

// シェーディングあり・スキニングなし
TECHNIQUE( main, vs_main, ps_main_wrap, Blend, WriteDepth, Default )

// シェーディングあり・スキニングあり
TECHNIQUE( skin, vs_skin, ps_main_wrap, Blend, WriteDepth, Default )

// シェーディングなし・スキニングあり
TECHNIQUE( flat_skin, vs_skin, ps_skin_wrap_flat, Blend, WriteDepth, Default )

// シェーディングあり・スキニングなし・シャドウあり
TECHNIQUE( main_with_shadow, vs_with_shadow, ps_with_shadow, Blend, WriteDepth, Default )

// シェーディングあり・スキニングなし・シャドウあり（同じモデルの物体をまとめて描く版。頂点シェーダーのほかは main_with_shadow と同じ）
TECHNIQUE( main_with_shadow_instanced, vs_with_shadow_instanced, ps_with_shadow, Blend, WriteDepth, Default )

// シェーディングあり・スキニングあり・シャドウあり
TECHNIQUE( skin_with_shadow, vs_skin_with_shadow, ps_with_shadow, Blend, WriteDepth, Default )
