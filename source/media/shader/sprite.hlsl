#include "common.hlsl"

/// 2D の絵と文字を画面に置く変換（sprite.fx・msdf.fx）
cbuffer SpriteConstantBuffer : register( b13 )
{
    row_major matrix Transform;
};
