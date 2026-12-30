#include "sprite.hlsl"

// ----------------------------------------
// for Sprite
// ----------------------------------------

Texture2D sprite_texture : register( t0 );

COMMON_POS_UV_COLOR vs_sprite( COMMON_POS_UV_COLOR input )
{
	COMMON_POS_UV_COLOR output = input;

	output.Position = mul( input.Position, Transform );

	return output;
}

float4 ps_sprite( COMMON_POS_UV_COLOR input ) : SV_Target
{
	return sprite_texture.Sample( texture_sampler, input.TexCoord ) * input.Color;
}

// スプライト描画
TECHNIQUE( sprite, vs_sprite, ps_sprite, Blend, NoDepthTest, Default )

// ----------------------------------------
// テクスチャなし・頂点カラーのみで塗りつぶし矩形を描画
// ----------------------------------------
float4 ps_sprite_color( COMMON_POS_UV_COLOR input ) : SV_Target
{
	return input.Color;
}

TECHNIQUE( sprite_color, vs_sprite, ps_sprite_color, Blend, NoDepthTest, Default )

// ----------------------------------------
// 乗算済みアルファのテクスチャ（UI の画像）を描画
//
// - テクスチャは読み込み時に RGB×A 済み（Direct3D11::load_texture_premultiplied）。
//   線形補間しても透明部分の色が縁ににじまない
// - ミップマップは使わない（縮小時にぼけたり、アトラスの隣の部品が混ざったりしないように）
// - 頂点カラーはストレートで渡ってくるので、ここで乗算済みにしてから掛け合わせる
// - アルファも「上に重ねる」合成にする（UI がバックバッファの α を上書きしない）
// ----------------------------------------
SamplerState ui_texture_sampler
{
	Filter = MIN_MAG_MIP_LINEAR;
	AddressU = Clamp;
	AddressV = Clamp;
	AddressW = Clamp;
	MaxLOD = 0;
};

BlendState PremultipliedBlend
{
	BlendEnable[ 0 ] = True;
	SrcBlend = ONE;
	DestBlend = INV_SRC_ALPHA;
	BlendOp = ADD;
	SrcBlendAlpha = ONE;
	DestBlendAlpha = INV_SRC_ALPHA;
	BlendOpAlpha = ADD;
};

float4 ps_sprite_premultiplied( COMMON_POS_UV_COLOR input ) : SV_Target
{
	const float4 tint = float4( input.Color.rgb * input.Color.a, input.Color.a );
	return sprite_texture.Sample( ui_texture_sampler, input.TexCoord ) * tint;
}

TECHNIQUE( sprite_premultiplied, vs_sprite, ps_sprite_premultiplied, PremultipliedBlend, NoDepthTest, Default )
