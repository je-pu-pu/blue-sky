/**
 * 光っている物の、まわりへにじむ光（HaloRenderSystem が使う）
 *
 * 板 1 枚が、光る線 1 本か、光る面 1 枚。線からの離れで濃さを決めて、光の色を画面に重ねる
 * （足し合わせると、明るい壁の前では白く飛んで、光の色が分からなくなる）。
 * 物の後ろに隠れるかは、画面の深度（particle_effect.hlsl と同じ t1・t6）を読んで、ここで決める
 */
cbuffer HaloConstantBuffer : register( b10 )
{
	float HaloCore;					// 芯の太さ（にじむ幅を 1 とする）
	float HaloSoftness;				// 物との境目をぼかす厚み (m)
	float HaloBias;					// この分だけ手前にあることにする (m)
	float HaloDepthSampleCount;		// 画面の深度の、1 画素の標本の数。1 なら t1、多ければ t6 を読む
	float HaloHalfWidth;			// 光る面の幅の半分（にじむ幅を 1 とする）。0 なら線か点
	float3 HaloPadding;
};

float get_halo_visibility( int2 at, float depth )
{
	const uint count = (uint) HaloDepthSampleCount;

	float sum = 0.f;
	for ( uint i = 0; i < count; ++i )
	{
		const float d = count > 1 ? particle_effect_depth_texture_ms.Load( at, i ) : particle_effect_depth_texture.Load( int3( at, 0 ) );
		sum += saturate( ( get_particle_effect_scene_depth( d ) - depth + HaloBias ) / HaloSoftness );
	}
	return sum / count;
}

float4 ps_halo( PARTICLE_EFFECT_PS_INPUT input ) : SV_Target
{
	// 線（0〜長さ）からの離れ。両端は丸くなる
	const float over = max( max( - input.TexCoord.x, input.TexCoord.x - input.Color.a ), 0.f );
	const float away = length( float2( over, max( abs( input.TexCoord.y ) - HaloHalfWidth, 0.f ) ) );
	clip( 1.f - away );

	const float fade = 1.f - away;
	const float halo = 0.75f * fade * fade * fade + 0.55f * exp( - away * away * 22.f );
	const float core = 1.f - smoothstep( HaloCore * 0.6f, HaloCore * 1.8f, away );

	const float visibility = get_halo_visibility( int2( input.Position.xy ), input.Depth ) * saturate( ( input.Depth - 0.1f ) / 0.4f );
	const float strength = max( input.Color.r, max( input.Color.g, input.Color.b ) );
	const float3 hue = input.Color.rgb / max( strength, 0.001f );

	if ( HaloHalfWidth > 0.f )
	{
		// 光る面 : 面の全体が明るく、内側ほど白に近い。縁の外は、線のときと同じように、まわりへにじむ
		const float2 inside = saturate( float2( min( input.TexCoord.x, input.Color.a - input.TexCoord.x ), HaloHalfWidth - abs( input.TexCoord.y ) ) / HaloHalfWidth );
		const float2 rise = inside * ( 2.f - inside );    // 縦と横を掛けて、角に折り目が出ないようにする
		const float heat = rise.x * rise.y;
		const float spread = 0.62f * fade * fade + 0.25f * exp( - away * away * 22.f );
		return float4( lerp( hue, 1.f, 0.10f + 0.42f * heat ), saturate( spread * strength ) * visibility );
	}

	return float4( lerp( hue, 1.f, saturate( core * 0.8f + exp( - away * away * 60.f ) * 0.25f ) ), saturate( ( halo + core * 0.75f ) * strength ) * visibility );
}

RasterizerState HaloRasterizerState
{
	CullMode = NONE;
	MultisampleEnable = True;
};

technique11 halo
{
	pass main
	{
		SetBlendState( Blend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( NoDepthTest, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_5_0, vs_particle_effect() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_5_0, ps_halo() ) );

		RASTERIZERSTATE = HaloRasterizerState;
	}
}
