#include "common.hlsl"
#include "unicolor.hlsl"
#include "sun_shadow.hlsl"
#include "box_surface.hlsl"
#include "matcap.hlsl"
#include "drawing_line.hlsl"

PS_INPUT vs_main( COMMON_POS_NORM_UV input, uint vertex_id : SV_VertexID )
{
	PS_INPUT output;

	output.Position = common_wvp_pos( input.Position );
	output.Normal = common_w_norm( input.Normal );
	output.TexCoord = input.TexCoord;
	output.Color = ObjectColor;

	/*
	output.Color = 
		( vertex_id + 8  ) % 32 / 32.f,
		( vertex_id + 16 ) % 32 / 32.f,
		( vertex_id + 24 ) % 32 / 32.f,
		1.f
	);
	*/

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

	static const float4 cascade_colors[ 4 ] = 
	{
		float4 ( 1.2f, 1.0f, 1.0f, 1.0f ),
		float4 ( 1.0f, 1.2f, 1.0f, 1.0f ),
		float4 ( 1.0f, 1.0f, 1.2f, 1.0f ),
		float4 ( 1.2f, 1.2f, 0.0f, 1.0f ),
	};

	return model_texture.Sample( wrap_texture_sampler, uv ) * shadow; // * cascade_colors[ cascade_index ];
}

float4 ps_main_wrap( PS_INPUT input ) : SV_Target
{
	// return common_sample_matcap( normalize( common_v_norm( input.Normal ) ) );
	// return float4( input.Normal * 0.5f + float3( 0.5f, 0.5f, 0.5f ), 1.f );

	float diffuse = ( 1.f - ( dot( input.Normal, ( float3 ) Light ) * 0.5f + 0.5f ) );
	return ps_with_paper_common( ( float3 ) input.Position, input.TexCoord, diffuse );

	return model_texture.Sample( wrap_texture_sampler, input.TexCoord ); // /* + input.Color */ * float4( input.Normal, 1.f );
}

/**
 * 陰影なし、スキニングあり、影なしのシェーダー
 */
float4 ps_skin_wrap_flat( PS_INPUT input ) : SV_Target
{
	return model_texture.Sample( wrap_texture_sampler, input.TexCoord );
}

/**
 * 陰影なし、スキニングあり、影なし + 紙の質感のシェーダー
 */
float4 ps_skin_wrap_flat_paper( PS_INPUT input ) : SV_Target
{
	float4 model_color = model_texture.Sample( wrap_texture_sampler, input.TexCoord );
	float4 paper_color = sample_paper_texture( input.Position.xy );
	float paper_factor = 0.25f;

	return float4( lerp( model_color.rgb, paper_color.rgb, float3( 1.f - paper_color.a, 1.f - paper_color.a , 1.f - paper_color.a ) * paper_factor ), model_color.a );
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

	// float4 output = ps_with_paper_common( ( float3 ) input.Position, input.TexCoord, diffuse );
	// clip( output.a - 0.0001f );
	// return output;
}

float4 ps_with_shadow_debug_cascade_level( PS_SHADOW_INPUT input ) : SV_Target
{
	const bool is_shadow = common_sample_is_shadow( input.ShadowTexCoord, input.Depth );

	if ( is_shadow )
	{
		const int cascade_index = common_shadow_cascade_index( input.Depth );

		float4 colors[ 4 ] = {
			{ 1.f, 0.f, 0.f, 1.f },
			{ 0.f, 1.f, 0.f, 1.f },
			{ 0.f, 0.f, 1.f, 1.f },
			{ 1.f, 1.f, 0.f, 1.f }
		};

		return 0.5 * colors[ cascade_index ] + 0.5 * model_texture.Sample( wrap_texture_sampler, input.TexCoord );
	}

	return model_texture.Sample( wrap_texture_sampler, input.TexCoord );
}

/**
 *
 */
float4 ps_with_shadow_debug_simple( PS_SHADOW_INPUT input ) : SV_Target
{
	// return common_sample_matcap( normalize( common_v_norm( input.Normal ) ) );

	const float diffuse = common_diffuse( input.Normal );
	return float4( diffuse, diffuse, diffuse, 1.f );

	const bool is_shadow = common_sample_is_shadow( input.ShadowTexCoord, input.Depth );

	if ( is_shadow )
	{
		return float4( diffuse * 0.5f, diffuse * 0.5f, diffuse * 0.5f, 1.f );
	}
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
technique11 main
{
	pass main
    {
		SetBlendState( Blend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

        SetVertexShader( CompileShader( vs_4_0, vs_main() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
        SetPixelShader( CompileShader( ps_4_0, ps_main_wrap() ) );

		RASTERIZERSTATE = Default;
    }
}

// シェーディングあり・スキニングあり
technique11 skin
{
	pass main
    {
		SetBlendState( Blend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

        SetVertexShader( CompileShader( vs_4_0, vs_skin() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
        SetPixelShader( CompileShader( ps_4_0, ps_main_wrap() ) );

		RASTERIZERSTATE = Default;
    }
}

// シェーディングなし・スキニングあり
technique11 flat_skin
{
	pass main
    {
		SetBlendState( Blend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

        SetVertexShader( CompileShader( vs_4_0, vs_skin() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
        SetPixelShader( CompileShader( ps_4_0, ps_skin_wrap_flat() ) );
		// SetPixelShader( CompileShader( ps_4_0, ps_skin_wrap_flat_paper() ) );

		RASTERIZERSTATE = Default;
    }
}

// シェーディングあり・スキニングなし・シャドウあり
technique11 main_with_shadow
{
	
	pass main
	{
		SetBlendState( Blend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_4_0, vs_with_shadow() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_with_shadow() ) );
		// SetPixelShader( CompileShader( ps_4_0, ps_with_shadow_debug_simple() ) );
		// SetPixelShader( CompileShader( ps_4_0, ps_with_shadow_debug_cascade_level() ) );

		RASTERIZERSTATE = Default;
	}
}

// シェーディングあり・スキニングなし・シャドウあり（同じモデルの物体をまとめて描く版。頂点シェーダーのほかは main_with_shadow と同じ）
technique11 main_with_shadow_instanced
{
	pass main
	{
		SetBlendState( Blend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_4_0, vs_with_shadow_instanced() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_with_shadow() ) );

		RASTERIZERSTATE = Default;
	}
}

// シェーディングあり・スキニングあり・シャドウあり
technique11 skin_with_shadow
{
	pass main
    {
		SetBlendState( Blend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

        SetVertexShader( CompileShader( vs_4_0, vs_skin_with_shadow() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
        SetPixelShader( CompileShader( ps_4_0, ps_with_shadow() ) );
		// SetPixelShader( CompileShader( ps_4_0, ps_with_shadow_debug_simple() ) );
		// SetPixelShader( CompileShader( ps_4_0, ps_with_shadow_debug_cascade_level() ) );

		RASTERIZERSTATE = Default;
    }
}


/**
 * モーションベクトル ( 速度 ) パス ( 案B / 段階0b )
 *
 * 現フレームと前フレームの画面位置 ( NDC ) の差を RG へ出力する。
 * 前フレーム行列 PrevWorld / PrevView / PrevProjection を使用。
 */
struct PS_VELOCITY_INPUT
{
	float4 Position : SV_POSITION;
	float4 CurClip  : TEXCOORD0;
	float4 PrevClip : TEXCOORD1;
};

PS_VELOCITY_INPUT vs_velocity( COMMON_POS_NORM_UV input )
{
	PS_VELOCITY_INPUT output;

	float4 cur  = common_wvp_pos( input.Position );
	float4 prev = mul( mul( mul( input.Position, PrevWorld ), PrevView ), PrevProjection );

	output.Position = cur;
	output.CurClip  = cur;
	output.PrevClip = prev;

	return output;
}

float2 ps_velocity( PS_VELOCITY_INPUT input ) : SV_Target
{
	float2 cur_ndc  = input.CurClip.xy  / input.CurClip.w;
	float2 prev_ndc = input.PrevClip.xy / input.PrevClip.w;
	return cur_ndc - prev_ndc;	// NDC 空間での速度 ( ハーネス側で画素へ変換 )
}

technique11 velocity
{
	pass main
	{
		SetBlendState( NoBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( VelocityDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_4_0, vs_velocity() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_velocity() ) );

		RASTERIZERSTATE = Default;
	}
}

/**
 * 法線と深度を書き出す（手描き風の表現の実験。post_effect/style.hlsl が読む）
 *
 * rgb : ビュー空間の法線（正規化済み）、a : ビュー空間の深度（カメラからの距離。何も描いていない所は 0）
 * メインのパスの深度を使い回す（VelocityDepth : 深度を書かず、LESS_EQUAL で比べる）。スキンメッシュは未対応
 */
struct PS_NORMAL_DEPTH_INPUT
{
	float4 Position : SV_POSITION;
	float3 Normal   : TEXCOORD0;
	float  Depth    : TEXCOORD1;
};

PS_NORMAL_DEPTH_INPUT vs_normal_depth( COMMON_POS_NORM_UV input )
{
	PS_NORMAL_DEPTH_INPUT output;

	const float4 view_position = mul( mul( input.Position, World ), View );

	output.Position = mul( view_position, Projection );
	output.Normal = mul( mul( float4( input.Normal, 0.f ), World ), View ).xyz;
	output.Depth = view_position.z;

	return output;
}

float4 ps_normal_depth( PS_NORMAL_DEPTH_INPUT input ) : SV_Target
{
	return float4( normalize( input.Normal ), input.Depth );
}

/// 骨で動く物。深度を負で書き、印にする（筆のデータを持たないので、stroke.hlsl の下塗りが細かく描く。ほかは絶対値で読む）
PS_NORMAL_DEPTH_INPUT vs_normal_depth_skin( VS_SKIN_INPUT input )
{
	PS_NORMAL_DEPTH_INPUT output;

	const float4 view_position = mul( mul( common_skinning_pos( input.Position, input.Bone, input.Weight ), World ), View );

	output.Position = mul( view_position, Projection );
	output.Normal = mul( mul( float4( common_skinning_norm( input.Normal, input.Bone, input.Weight ), 0.f ), World ), View ).xyz;
	output.Depth = -view_position.z;

	return output;
}

technique11 normal_depth_skin
{
	pass main
	{
		SetBlendState( NoBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( VelocityDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_4_0, vs_normal_depth_skin() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_normal_depth() ) );

		RASTERIZERSTATE = Default;
	}
}

technique11 normal_depth
{
	pass main
	{
		SetBlendState( NoBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( VelocityDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_4_0, vs_normal_depth() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_normal_depth() ) );

		RASTERIZERSTATE = Default;
	}
}

/// 同じものを、深度も書きながら描く（筆を 1 本ずつ描いた後に、物体の深度へ戻す）
technique11 normal_depth_write
{
	pass main
	{
		SetBlendState( NoBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_4_0, vs_normal_depth() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_normal_depth() ) );

		RASTERIZERSTATE = Default;
	}
}


/**
 *
 *
 *
 */
COMMON_POS_COLOR vs_line_cube( COMMON_POS_COLOR input )
{
	COMMON_POS_COLOR output;

	output.Position = vs_common_wvp_pos_to_pos( input.Position );
	output.Color = input.Color;
	
	return output;
}

void add_point( inout TriangleStream<COMMON_POS_UV_COLOR> TriStream , in COMMON_POS_COLOR input, in float power, in float angle )
{
	const float screen_width = ScreenWidth;
	const float screen_height = ScreenHeight;
	const float screen_ratio = ( screen_height / screen_width );

    const float l = 0.1f * power;
	const float hw = l * 0.5f;
	const float hh = l * 0.5f;
	
	COMMON_POS_UV_COLOR output[ 4 ];
	
	const float w_original = input.Position.w;
	const float perspective_cancel_factor = 1.f; // 0.f .. 1.f
	
	if ( perspective_cancel_factor > 0.f )
	{
		input.Position /= input.Position.w * perspective_cancel_factor;		  
	}
	
	const float2x2 rot = float2x2 (
		cos( angle ), sin( angle ),
		-sin( angle ), cos( angle ) );
	
	// left top
	output[ 0 ].Position = input.Position + float4( mul( float2( -hw, -hh ), rot ), 0.f, 0.f ) * float4( screen_ratio, 1.f, 1.f, 1.f );
	output[ 0 ].TexCoord.xy = float2( 0.f, 1.f );

	// right top
	output[ 1 ].Position = input.Position + float4( mul( float2( +hw, -hh ), rot ), 0.f, 0.f ) * float4( screen_ratio, 1.f, 1.f, 1.f );
	output[ 1 ].TexCoord.xy = float2( 1.f, 1.f );

	// left bottom
	output[ 2 ].Position = input.Position + float4( mul( float2( -hw, +hh ), rot ), 0.f, 0.f ) * float4( screen_ratio, 1.f, 1.f, 1.f );
	output[ 2 ].TexCoord.xy = float2( 0.f, 0.f );

	// right bottom
	output[ 3 ].Position = input.Position + float4( mul( float2( +hw, +hh ), rot ), 0.f, 0.f ) * float4( screen_ratio, 1.f, 1.f, 1.f );
	output[ 3 ].TexCoord.xy = float2( 1.f, 0.f );

	for ( uint y = 0; y < 4; ++y )
	{
		if ( perspective_cancel_factor > 0.f )
		{
			output[ y ].Position *= w_original * perspective_cancel_factor;			 
		}
		
		output[ y ].Color = input.Color;
	}

	TriStream.Append( output[ 0 ] );
	TriStream.Append( output[ 2 ] );
	TriStream.Append( output[ 1 ] );
	TriStream.Append( output[ 3 ] );
	TriStream.RestartStrip();
}

COMMON_POS_COLOR interpolate( COMMON_POS_COLOR a, COMMON_POS_COLOR b, float r )
{
	COMMON_POS_COLOR output;
	
	output.Position = a.Position * r + b.Position * ( 1.f - r );
	output.Color = a.Color * r + b.Color * ( 1.f - r );

	return output;
}

static const int MaxVertexCount = 102;
static const int MaxPointCount = ( MaxVertexCount / 4 );

[maxvertexcount(102)]
void gs_line_cube( line COMMON_POS_COLOR input[2], inout TriangleStream<COMMON_POS_UV_COLOR> Stream, uint primitive_id : SV_PrimitiveID )
{
	input[ 0 ].Position /= input[ 0 ].Position.w;
	input[ 1 ].Position /= input[ 1 ].Position.w;
	
	COMMON_POS_COLOR v = input[ 0 ];
	
    const float direction_randomize_factor = 0.5f; // 0.1f; // 0.0025f; // 線の荒々しさ ( 線の方向のズレやすさ )
	
	float3 dp_original = ( ( input[ 1 ].Position - v.Position ) / MaxPointCount ).xyz;
	float dp_original_length = length( dp_original );
	float3 dp = dp_original;
	float4 dc = ( input[ 1 ].Color - v.Color ) / MaxPointCount;
	
	const float max_random_degree = 15.f; // 本来進むべき方向からのズレを何度まで許可するか？

	const float power_randomize_factor = 0.f; // 0.5f;
	const float min_power = 0.9f; // 0.5f;
	const float max_power = 1.1f; // 1.5f;
	
	float power = 1.f;
	float ap = 0.1f;
	
	const int bpm = 120;
	const int random_seed = round( Time * ( bpm / 60 ) * 4 );

	for ( int n = 0; n < MaxPointCount; n++ )
	{
		add_point( Stream, v, power, atan2( dp.y, dp.x ) );
		
		const float3 random_direction = normalize( float3( random( random_seed * primitive_id + n ) - 0.5f, random( random_seed + primitive_id + n ) - 0.5f, random( random_seed - primitive_id + n ) - 0.5f ) );
        dp += random_direction * direction_randomize_factor;
		dp *= power;
		
		// 線の進む距離を一定の範囲内に収める
		if ( length( dp ) < dp_original_length * 0.5f )
		{
			dp = normalize( dp ) * dp_original_length * 0.5f;
		}
		else if ( length( dp ) > dp_original_length * 1.5f )
		{
			dp = normalize( dp ) * dp_original_length * 1.5f;
		}
		
		// 線の方向が初期の方向からズレ過ぎたら正しい向きに直す
		if ( dot( normalize( dp_original ), normalize( dp ) ) < 1.f - ( max_random_degree / 90.f ) )
		{
			dp = ( ( input[ 1 ].Position - v.Position ) / ( MaxPointCount - n ) ).xyz;	// float4 → float3（以前は暗黙の切り捨てで警告が出ていた）
		}

		power *= 1.f + ( random( random_seed * primitive_id + n ) - 0.5f ) * power_randomize_factor;
		power = clamp( power, min_power, max_power );
		
		// dc *= power;
		
		v.Position += float4( dp, 0.f );
		v.Color += dc;
	}
}

float4 ps_line_cube( COMMON_POS_UV_COLOR input ) : SV_Target
{
	float4 output = pen_texture.Sample( texture_sampler, input.TexCoord ) * input.Color;

	if ( output.a <= 0.95f )
	{
		discard;
	}
	else
    {
        // output.a = 0.5f;
    }

	return output;
	// return input.Color;
}

BlendState LineCubeBlend
{
	BlendEnable[ 0 ] = True;
	
	SrcBlend = SRC_ALPHA;
	DestBlend = INV_SRC_ALPHA;
	
	// SrcBlend = ONE;
	// DestBlend = ONE;

	// AlphaToCoverageEnable = False;
};

technique11 line_cube
{
	pass main
    {
		SetBlendState( LineCubeBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

        SetVertexShader( CompileShader( vs_4_0, vs_line_cube() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( CompileShader( gs_4_0, gs_line_cube() ) );
		// SetGeometryShader( NULL );
        SetPixelShader( CompileShader( ps_4_0, ps_line_cube() ) );

		// RASTERIZERSTATE = WireframeRasterizerState;
		RASTERIZERSTATE = Default;
    }
}

#include "flat.hlsl"
#include "lit.hlsl"
#include "lit_instanced.hlsl"
#include "flat_instanced.hlsl"
#include "box_surface_instanced.hlsl"
#include "normal_depth_instanced.hlsl"
#include "sun_shadow_map.hlsl"

#include "tessellation.hlsl"
#include "shadow_map.hlsl"

#include "sky_box.hlsl"
#include "ground.hlsl"
#include "billboard.hlsl"
#include "particle_effect.hlsl"
#include "halo.hlsl"

#include "2d.hlsl"
#include "sprite.hlsl"
#include "fader.hlsl"

#include "canvas.hlsl"

#include "point_sprite.hlsl"

#include "msdf.hlsl"

#include "debug_axis.hlsl"
#include "debug_bullet.hlsl"

#include "post_effect/common.hlsl"
#include "post_effect/default.hlsl"
#include "post_effect/chromatic_aberration.hlsl"
#include "post_effect/hand_drawing.hlsl"
#include "post_effect/id_to_color.hlsl"
#include "post_effect/noise.hlsl"
#include "post_effect/beat_pulse.hlsl"
#include "post_effect/recolor.hlsl"
#include "post_effect/style.hlsl"
#include "stroke.hlsl"
#include "human_touch.hlsl"
