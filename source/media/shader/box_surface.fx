#include "common.hlsl"
#include "instance.hlsl"
#include "sun_shadow.hlsl"

/**
 * 箱にテクスチャを貼るシェーダー（陰影つき。SunShadowSystem のあるシーンでは、影も受ける）
 *
 * モデルの UV は使わず、箱の向きと大きさから貼り方を決めるので、どんな大きさの箱でも模様が伸びない。
 * 横の面には t0、上と下の面には t1 を貼る。
 */
cbuffer BoxSurfaceConstantBuffer : register( b10 )
{
	float4 BoxSurfaceColor;		// テクスチャに掛ける色
	float BoxSurfaceTile;		// 模様 1 枚の大きさ (m)
	float BoxSurfaceFit;		// 0 : 世界の座標で続ける　1 : 面の中に割り切れる数だけ並べる　2 : 1 面に 1 枚　3 : モデルの UV（箱でない物）　4 : 室外機（絵の左 2/3 が正面、右 1/3 が側面）　5 : 1 と同じだが、縦は世界の高さで階にそろえる
	float BoxSurfaceGrime;		// 地面に近い所の暗さ (0..1)
	float BoxSurfaceStorey;		// 建物の 1 階ぶんの高さ (m)。横の面の縦だけ、模様 1 枚をこの高さにする（0 なら BoxSurfaceTile と同じ）
	float BoxSurfaceWeather;	// 広い壁の、年月のむら（0 で無し）。打ち継ぎごとの色の違い・大きなしみ・雨だれで、模様の繰り返しを目立たなくする
};

Texture2D box_side_texture : register( t0 );
Texture2D box_top_texture  : register( t1 );

struct BOX_SURFACE_PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
	float3 Normal   : NORMAL0;		// 世界での向き
	float2 Height   : TEXCOORD1;	// x : 世界での高さ (m)　y : 上下の面なら 1
	float3 World    : TEXCOORD2;
};

/// object_world : 物体の World 行列（まとめて描くときは、物体ごとの入れ物から読んだもの。vs_box_surface_instanced）
BOX_SURFACE_PS_INPUT box_surface_vertex( COMMON_POS_NORM_UV input, matrix object_world )
{
	BOX_SURFACE_PS_INPUT output;

	const float3 world = common_mul_world( input.Position, object_world ).xyz;
	const float3 size  = float3( length( object_world[ 0 ].xyz ), length( object_world[ 1 ].xyz ), length( object_world[ 2 ].xyz ) );
	output.Position = mul( mul( float4( world, 1.f ), View ), Projection );

	// box-1x1x1 は底面の中心が原点なので、角から測り直す
	const float3 local = ( input.Position.xyz + float3( 0.5f, 0.f, 0.5f ) ) * size;
	const float3 p = BoxSurfaceFit < 0.5f ? world : local;
	const float3 n = input.Normal;
	const float3 a = abs( n );

	float2 uv;
	float2 extent;

	if ( a.y > 0.5f )
	{
		uv = float2( p.x, -p.z );
		extent = size.xz;
	}
	else if ( a.x > 0.5f )
	{
		uv = float2( n.x > 0.f ? p.z : -p.z, -p.y );
		extent = size.zy;
	}
	else
	{
		uv = float2( n.z > 0.f ? -p.x : p.x, -p.y );
		extent = size.xy;
	}

	if ( BoxSurfaceFit > 4.5f && a.y < 0.5f )
	{
		// 途中でくり抜かれた建物でも、窓と床の高さがそろう
		uv = float2( uv.x * max( 1.f, round( extent.x / BoxSurfaceTile ) ) / extent.x, -world.y / BoxSurfaceStorey );
	}
	else if ( BoxSurfaceFit > 3.5f && BoxSurfaceFit < 4.5f )
	{
		uv /= extent;
		if ( a.y < 0.5f )
		{
			// 広い方の面を正面にする。高い物は、上下に重ねる
			const float beside = a.x > 0.5f ? size.x : size.z;
			const bool is_side = extent.x < beside - 0.01f || ( extent.x < beside + 0.01f && a.x > 0.5f );
			if ( ( a.x > 0.5f && n.x < 0.f ) || ( a.z > 0.5f && n.z > 0.f ) ) { uv.x += 1.f; }    // 0 .. 1 にそろえる
			uv.x = is_side ? lerp( 0.672f, 0.996f, uv.x ) : lerp( 0.004f, 0.662f, uv.x );
			uv.y *= max( 1.f, round( extent.y / BoxSurfaceTile ) );
		}
	}
	else if ( BoxSurfaceFit > 2.5f && BoxSurfaceFit < 4.5f )
	{
		uv = input.TexCoord;
	}
	else if ( BoxSurfaceFit > 1.5f && BoxSurfaceFit < 4.5f )
	{
		uv /= extent;
	}
	else if ( BoxSurfaceFit > 0.5f )
	{
		uv *= max( float2( 1.f, 1.f ), round( extent / float2( BoxSurfaceTile, a.y < 0.5f && BoxSurfaceStorey > 0.f ? BoxSurfaceStorey : BoxSurfaceTile ) ) ) / extent;
	}
	else
	{
		uv /= BoxSurfaceTile;
	}

	output.TexCoord = uv;
	output.Normal = common_w_norm_w( n, object_world );
	output.Height = float2( world.y, a.y > 0.5f && ( BoxSurfaceFit < 2.5f || BoxSurfaceFit > 3.5f ) ? 1.f : 0.f );

	output.World = world;

	return output;
}

BOX_SURFACE_PS_INPUT vs_box_surface( COMMON_POS_NORM_UV input )
{
	return box_surface_vertex( input, World );
}

/// 格子の点ごとの、決まった乱数 (0..1)
float box_surface_hash( float2 p )
{
	p = frac( p * float2( 0.1031f, 0.1030f ) );
	p += dot( p, p.yx + 33.33f );
	return frac( ( p.x + p.y ) * p.x );
}

/// なめらかなむら (0..1)
float box_surface_noise( float2 p )
{
	const float2 i = floor( p ), f = frac( p ), t = f * f * ( 3.f - 2.f * f );
	return lerp(
		lerp( box_surface_hash( i ), box_surface_hash( i + float2( 1.f, 0.f ) ), t.x ),
		lerp( box_surface_hash( i + float2( 0.f, 1.f ) ), box_surface_hash( i + float2( 1.f, 1.f ) ), t.x ), t.y );
}

/// 広い壁の、年月のむら（色に掛ける）。場所は世界の座標で決まるので、箱の切れ目でもつながる
float3 box_surface_weather( float3 world )
{
	// 軸に沿った壁では、x か z の片方が動かないので、和が壁に沿った位置になる
	const float2 p = float2( world.x + world.z + 200.f, world.y );

	const float cast_block = box_surface_hash( floor( float2( p.x / 7.f, p.y / 6.4f ) ) + 11.f ) - 0.5f;		// コンクリートを打った区切りごとの色の違い
	const float stain = box_surface_noise( p / float2( 6.f, 4.f ) ) * 0.65f + box_surface_noise( p / 1.7f + 31.f ) * 0.35f;
	const float drip = smoothstep( 0.52f, 0.85f, box_surface_noise( float2( p.x / 0.45f, p.y / 9.f ) + 57.f ) ) * smoothstep( 0.25f, 0.8f, box_surface_noise( p / float2( 5.f, 7.f ) + 83.f ) );

	const float3 dark = float3( 0.62f, 0.62f, 0.60f ), light = float3( 1.14f, 1.12f, 1.07f );
	return ( lerp( dark, light, stain ) + cast_block * 0.16f ) * lerp( float3( 1.f, 1.f, 1.f ), float3( 0.60f, 0.57f, 0.52f ), drip );
}

/// 面の明るさ。日なたは温かく、日陰は空の色を映して青くする
float3 box_surface_light( float3 world, float3 normal )
{
	const float n = dot( -Light.xyz, normal );
	float d = n * 0.5f + 0.5f;

	// 太陽に向いた面が陰に入ると、向いているほど暗くなる（真横の面で、陰と日なたがつながる）
	[branch] if ( n > 0.f ) { d = lerp( 0.5f - n * 0.35f, d, sun_light( world, normal ) ); }

	return lerp( float3( 0.50f, 0.58f, 0.78f ), float3( 1.30f, 1.22f, 1.06f ), saturate( d ) );
}

float4 ps_box_surface( BOX_SURFACE_PS_INPUT input ) : SV_Target
{
	const float3 side = box_side_texture.Sample( wrap_texture_sampler, input.TexCoord ).rgb;
	const float3 top  = box_top_texture.Sample( wrap_texture_sampler, input.TexCoord ).rgb;
	const float  is_top = step( 0.5f, input.Height.y );

	float3 color = lerp( side, top, is_top ) * BoxSurfaceColor.rgb * box_surface_light( input.World, normalize( input.Normal ) );

	// 壁の足元にたまった汚れと暗がり
	color *= 1.f - BoxSurfaceGrime * ( 1.f - is_top ) * ( 1.f - smoothstep( 0.f, 0.9f, input.Height.x ) );

	color *= lerp( float3( 1.f, 1.f, 1.f ), box_surface_weather( input.World ), BoxSurfaceWeather * ( 1.f - is_top ) );

	return float4( color, 1.f );
}

TECHNIQUE( box_surface, vs_box_surface, ps_box_surface, NoBlend, WriteDepth, Default )

/**
 * 箱にテクスチャを貼るシェーダーの、同じ模様の箱をまとめて描く版
 *
 * 見た目は box_surface と同じ。World 行列だけを、物体ごとの入れ物（instance.hlsl の InstanceWorldMatrices）から読む。
 */
BOX_SURFACE_PS_INPUT vs_box_surface_instanced( VS_INSTANCED_INPUT input )
{
	COMMON_POS_NORM_UV vertex;
	vertex.Position = input.Position;
	vertex.Normal = input.Normal;
	vertex.TexCoord = input.TexCoord;
	return box_surface_vertex( vertex, InstanceWorldMatrices[ input.InstanceID ].World );
}

TECHNIQUE( box_surface_instanced, vs_box_surface_instanced, ps_box_surface, NoBlend, WriteDepth, Default )
