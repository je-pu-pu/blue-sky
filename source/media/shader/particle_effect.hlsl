/**
 * 粒子の効果（煙・土ぼこりなど。絵を貼った板を重ねて描く。ParticleEffectSystem が使う）
 *
 * t0 : 粒の絵。赤・緑・青は、右・上・左から光を当てたときの明るさ。不透明度は濃さ
 * t1 : 画面の深度（MSAA なし）　t6 : 画面の深度（MSAA。ほかのシェーダーは 6 番を使わない。種類の違うテクスチャが残っていると誤りになる）。どちらを読むかは ParticleEffectDepthSampleCount で決まる
 *      （結ばなかった方には、前に描いた物の絵が残っていることがある。中身を調べて選ぶと、取り違える）
 * 深度は、描画先から外して読む。物の後ろに隠れるかも、物との境目のぼかしも、ここで決める
 */
cbuffer ParticleEffectConstantBuffer : register( b10 )
{
	float4 ParticleEffectSunColor;		// 日の当たる所に足す色
	float4 ParticleEffectShadeColor;		// 陰の色（空の光）
	float ParticleEffectSoftness;		// 物との境目をぼかす厚み (m)
	float ParticleEffectNear;			// 目の近くで薄れはじめる距離 (m)
	float ParticleEffectDepthSampleCount;	// 画面の深度の、1 画素の標本の数。1 なら t1、多ければ t6 を読む
	float ParticleEffectPadding;
};

Texture2D< float4 > particle_effect_texture : register( t0 );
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

/// 物との境目のぼかし（物の後ろなら 0）
float get_particle_effect_softness( int2 at, float depth )
{
	const uint count = (uint) ParticleEffectDepthSampleCount;

	float sum = 0.f;
	for ( uint i = 0; i < count; ++i )
	{
		const float d = count > 1 ? particle_effect_depth_texture_ms.Load( at, i ) : particle_effect_depth_texture.Load( int3( at, 0 ) );
		sum += saturate( ( get_particle_effect_scene_depth( d ) - depth ) / ParticleEffectSoftness );
	}
	return sum / count;
}

float4 ps_particle_effect( PARTICLE_EFFECT_PS_INPUT input ) : SV_Target
{
	const float4 t = particle_effect_texture.Sample( texture_sampler, input.TexCoord );
	float alpha = t.a * input.Color.a * saturate( ( input.Depth - 0.15f ) / ParticleEffectNear );
	clip( alpha - 0.004f );

	alpha *= get_particle_effect_softness( int2( input.Position.xy ), input.Depth );

	const float sun = dot( t.rgb, input.Color.rgb );
	return float4( ParticleEffectShadeColor.rgb * ( 0.70f + 0.55f * t.g ) + ParticleEffectSunColor.rgb * sun, alpha );
}

RasterizerState ParticleEffectRasterizerState
{
	CullMode = NONE;
	MultisampleEnable = True;
};

technique11 particle_effect
{
	pass main
	{
		SetBlendState( Blend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( NoDepthTest, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_5_0, vs_particle_effect() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_5_0, ps_particle_effect() ) );

		RASTERIZERSTATE = ParticleEffectRasterizerState;
	}
}
