#include "common.hlsl"

/**
 * 画面の奥行きを読みながら、板を重ねて描くもの（粒子の効果・にじむ光）の共通の部分
 *
 * 画面の深度は t1（MSAA なし）か t6（MSAA。ほかのシェーダーは 6 番を使わない。種類の違うテクスチャが残っていると誤りになる）
 */
Texture2D< float > particle_effect_depth_texture : register( t1 );
Texture2DMS< float > particle_effect_depth_texture_ms : register( t6 );

struct PARTICLE_EFFECT_PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
	float4 Color    : COLOR0;		// rgb : 右・上・左の明るさに掛ける重み　a : 濃さ
	float  Depth    : TEXCOORD1;	// 目からの奥行き (m)
};

PARTICLE_EFFECT_PS_INPUT vs_particle_effect( COMMON_POS_UV_COLOR input )
{
	PARTICLE_EFFECT_PS_INPUT output;
	const float4 view = mul( float4( input.Position.xyz, 1.f ), View );
	output.Position = mul( view, Projection );
	output.TexCoord = input.TexCoord;
	output.Color = input.Color;
	output.Depth = view.z;
	return output;
}

/// 深度の値から、目からの奥行き (m) を求める
float get_particle_effect_scene_depth( float d )
{
	return Projection[ 3 ][ 2 ] / min( d - Projection[ 2 ][ 2 ], -0.0000001f );
}
