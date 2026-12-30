#include "particle.hlsl"

/**
 * 光っている物の、まわりへにじむ光（HaloRenderSystem が使う）
 *
 * 板 1 枚が、光る線 1 本か、光る面 1 枚。線からの離れで濃さを決めて、光の色を画面に重ねる
 * （足し合わせると、明るい壁の前では白く飛んで、光の色が分からなくなる）。
 * 物の後ろに隠れるかは、画面の深度（particle.hlsl の t1・t6）を読んで、ここで決める
 */
cbuffer Material : register( b10 )
{
	float core = 0.1f;					// 芯の太さ（にじむ幅を 1 とする）
	float softness = 0.12f;				// 物との境目をぼかす厚み (m)
	float bias = 0.12f;					// この分だけ手前にあることにする (m)
	float depth_sample_count = 1.f;		// 画面の深度の、1 画素の標本の数。1 なら t1、多ければ t6 を読む
	float half_width;			// 光る面の幅の半分（にじむ幅を 1 とする）。0 なら線か点
};

float get_halo_visibility( int2 at, float depth )
{
	const uint count = (uint) depth_sample_count;

	float sum = 0.f;
	for ( uint i = 0; i < count; ++i )
	{
		const float d = count > 1 ? particle_effect_depth_texture_ms.Load( at, i ) : particle_effect_depth_texture.Load( int3( at, 0 ) );
		sum += saturate( ( get_particle_effect_scene_depth( d ) - depth + bias ) / softness );
	}
	return sum / count;
}

float4 ps_halo( PARTICLE_EFFECT_PS_INPUT input ) : SV_Target
{
	// 線（0〜長さ）からの離れ。両端は丸くなる
	const float over = max( max( - input.TexCoord.x, input.TexCoord.x - input.Color.a ), 0.f );
	const float away = length( float2( over, max( abs( input.TexCoord.y ) - half_width, 0.f ) ) );
	clip( 1.f - away );

	const float fade = 1.f - away;
	const float halo = 0.75f * fade * fade * fade + 0.55f * exp( - away * away * 22.f );
	const float center = 1.f - smoothstep( core * 0.6f, core * 1.8f, away );

	const float visibility = get_halo_visibility( int2( input.Position.xy ), input.Depth ) * saturate( ( input.Depth - 0.1f ) / 0.4f );
	const float strength = max( input.Color.r, max( input.Color.g, input.Color.b ) );
	const float3 hue = input.Color.rgb / max( strength, 0.001f );

	if ( half_width > 0.f )
	{
		// 光る面 : 面の全体が明るく、内側ほど白に近い。縁の外は、線のときと同じように、まわりへにじむ
		const float2 inside = saturate( float2( min( input.TexCoord.x, input.Color.a - input.TexCoord.x ), half_width - abs( input.TexCoord.y ) ) / half_width );
		const float2 rise = inside * ( 2.f - inside );    // 縦と横を掛けて、角に折り目が出ないようにする
		const float heat = rise.x * rise.y;
		const float spread = 0.62f * fade * fade + 0.25f * exp( - away * away * 22.f );
		return float4( lerp( hue, 1.f, 0.10f + 0.42f * heat ), saturate( spread * strength ) * visibility );
	}

	return float4( lerp( hue, 1.f, saturate( center * 0.8f + exp( - away * away * 60.f ) * 0.25f ) ), saturate( ( halo + center * 0.75f ) * strength ) * visibility );
}

TECHNIQUE( halo, vs_particle_effect, ps_halo, Blend, NoDepthTest, TwoSided )
