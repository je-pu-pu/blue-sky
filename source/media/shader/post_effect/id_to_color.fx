#include "post_effect.hlsl"

Texture2D< uint > source_uint_texture : register( t0 ); /// ポストエフェクト適用前のレンダリング結果が書き込まれているテクスチャ

/**
 * ID -> 色 変換ポストエフェクト
 */
float4 ps_post_effect_id_to_color( COMMON_POS_UV input ) : SV_Target
{
	float4 colors[] = {
		{ 1.f, 0.f, 0.f, 1.f },
		{ 0.f, 1.f, 0.f, 1.f },
		{ 0.f, 0.f, 1.f, 1.f },
		{ 1.f, 1.f, 0.f, 1.f },
		{ 1.f, 0.f, 1.f, 1.f },
		{ 0.f, 1.f, 1.f, 1.f },
	};

	float2 texture_size;

	source_uint_texture.GetDimensions( texture_size.x, texture_size.y );

	uint id = source_uint_texture.Load( float3( input.TexCoord * texture_size, 0 ) );

	return colors[ id % 6 ] * 0.5 + 0.5;
}

TECHNIQUE( post_effect_id_to_color, vs_post_effect, ps_post_effect_id_to_color, NoBlend, NoDepthTest, Default )
