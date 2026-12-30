#include "tessellation.hlsl"

/**
 * 風船をなめらかにして、顔の形に押し出す
 *
 * 三角形を細かく分け（split）、頂点の向きに合わせてふくらませ（smoothness）、画像の明るさだけ面の外へ動かす（push）。
 * 押し出しは、分けて増えた点を動かす。分ける数が少ないと、動かす点が足りず、顔の形にならない。
 */
cbuffer Material : register( b10 )
{
	float split = 1.f;			// 三角形の 1 辺を、いくつに分けるか（1 〜 64）
	float smoothness = 0.5f;	// 丸くふくらませる強さ（0 なら平らなまま）
	float push;					// 押し出す量（1 で、画像の明るさの差がそのまま m になる）
	float detail;				// 細かい向きの絵を効かせる強さ
	float gloss = 0.5f;			// つやの強さ
};

Texture2D displacement_texture : register( t4 );	// 押し出す高さ（0.5 が動かない所）

struct BALLOON_PS_INPUT
{
	float4 Position : SV_POSITION;
	float3 Normal   : NORMAL0;
	float2 TexCoord : TEXCOORD0;
	float3 World    : TEXCOORD1;
};

TESSELLATION_FACTOR hs_balloon_constant( InputPatch< COMMON_POS_NORM_UV, 3 > input )
{
	return make_tessellation_factor( split );
}

[domain("tri")]
[partitioning("fractional_odd")]
[outputtopology("triangle_cw")]
[outputcontrolpoints(3)]
[patchconstantfunc("hs_balloon_constant")]
COMMON_POS_NORM_UV hs_balloon( InputPatch< COMMON_POS_NORM_UV, 3 > patch, uint n : SV_OutputControlPointID )
{
	return patch[ n ];
}

[domain("tri")]
BALLOON_PS_INPUT ds_balloon( TESSELLATION_FACTOR input, float3 uvw : SV_DomainLocation, const OutputPatch< COMMON_POS_NORM_UV, 3 > patch )
{
	const COMMON_POS_NORM_UV v = interpolate_patch( patch, uvw );
	const float3 normal = normalize( v.Normal );
	const float height = displacement_texture.SampleLevel( texture_sampler, v.TexCoord, 0 ).r - 0.5f;

	float4 position = phong_tessellation( patch, uvw, smoothness );
	position.xyz += normal * height * push;

	BALLOON_PS_INPUT output;
	output.Position = common_wvp_pos( position );
	output.Normal = common_w_norm( normal );
	output.TexCoord = v.TexCoord;
	output.World = mul( position, World ).xyz;

	return output;
}

/// 向きの絵で、面の向きを細かく変える（UV の右と下が、世界のどちらを向くかを、隣の画素との差から求める）
float3 get_balloon_normal( BALLOON_PS_INPUT input )
{
	const float3 n = normalize( input.Normal );
	const float3 dx = ddx( input.World ), dy = ddy( input.World );
	const float2 ux = ddx( input.TexCoord ), uy = ddy( input.TexCoord );

	const float3 dx_perpendicular = cross( n, dx ), dy_perpendicular = cross( dy, n );
	const float3 tangent   = dy_perpendicular * ux.x + dx_perpendicular * uy.x;
	const float3 bitangent = dy_perpendicular * ux.y + dx_perpendicular * uy.y;
	const float scale = rsqrt( max( max( dot( tangent, tangent ), dot( bitangent, bitangent ) ), 1e-20f ) );

	const float2 slope = ( normal_texture.Sample( texture_sampler, input.TexCoord ).xy * 2.f - 1.f ) * detail;

	return normalize( n + ( tangent * slope.x - bitangent * slope.y ) * scale );
}

float4 ps_balloon( BALLOON_PS_INPUT input ) : SV_Target
{
	const float3 n = get_balloon_normal( input );
	const float3 to_light = -normalize( Light.xyz );
	const float3 to_eye = normalize( mul( ( float3x3 ) View, -View[ 3 ].xyz ) - input.World );

	const float diffuse = saturate( dot( n, to_light ) * 0.5f + 0.5f );
	const float shine = pow( saturate( dot( n, normalize( to_light + to_eye ) ) ), 60.f ) * gloss;
	const float3 color = model_texture.Sample( texture_sampler, input.TexCoord ).rgb;

	return float4( color * lerp( 0.25f, 1.f, diffuse * diffuse ) + shine, 1.f );
}

float4 ps_balloon_line( BALLOON_PS_INPUT input ) : SV_Target
{
	return float4( 0.08f, 0.02f, 0.05f, 1.f );
}

/// 三角形の辺だけを、面より少し手前に描く
RasterizerState BalloonLine
{
	FillMode = WIREFRAME;
	CullMode = BACK;
	DepthBias = -200;
	SlopeScaledDepthBias = -1.f;
	MultisampleEnable = True;
};

TECHNIQUE_TESSELLATION( balloon, vs_pass_through, hs_balloon, ds_balloon, ps_balloon, NoBlend, WriteDepth, Default )
TECHNIQUE_TESSELLATION( balloon_line, vs_pass_through, hs_balloon, ds_balloon, ps_balloon_line, NoBlend, NoWriteDepth, BalloonLine )
