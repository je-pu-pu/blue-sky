#include "common.hlsl"

/**
 * 面を細かく分けて、なめらかにする（テッセレーション）ための共通の部品
 *
 * GPU の中の流れ : 頂点 → 三角形ごとに分ける数を決める（Hull） → GPU が三角形を分ける → 増えた点を置く（Domain） → 塗る（Pixel）
 */

/// 分ける数
struct TESSELLATION_FACTOR
{
	float factor[ 3 ]  : SV_TessFactor;			// 辺ごと
	float inner_factor : SV_InsideTessFactor;	// 内側
};

/// 辺も内側も、同じ数で分ける
TESSELLATION_FACTOR make_tessellation_factor( float factor )
{
	TESSELLATION_FACTOR output;
	output.factor[ 0 ] = output.factor[ 1 ] = output.factor[ 2 ] = output.inner_factor = factor;
	return output;
}

/// 頂点をそのまま渡す（位置を画面へ写すのは、分けた後で行う）
COMMON_POS_NORM_UV vs_pass_through( COMMON_POS_NORM_UV input )
{
	return input;
}

/// 分けた点の、位置・向き・UV を、三角形の頂点から割り出す（まだ平らなまま）
COMMON_POS_NORM_UV interpolate_patch( const OutputPatch< COMMON_POS_NORM_UV, 3 > patch, float3 uvw )
{
	COMMON_POS_NORM_UV output;

	output.Position = patch[ 0 ].Position * uvw.x + patch[ 1 ].Position * uvw.y + patch[ 2 ].Position * uvw.z;
	output.Normal   = patch[ 0 ].Normal   * uvw.x + patch[ 1 ].Normal   * uvw.y + patch[ 2 ].Normal   * uvw.z;
	output.TexCoord = patch[ 0 ].TexCoord * uvw.x + patch[ 1 ].TexCoord * uvw.y + patch[ 2 ].TexCoord * uvw.z;

	return output;
}

/**
 * フォンテッセレーション : 平らな三角形の中の点を、頂点の向きに合わせてふくらませる
 *
 * 頂点ごとに「その頂点に接する面」へ点を写し、3 つの結果を混ぜる。smoothness は、ふくらませる強さ（0 なら平らなまま）
 */
float4 phong_tessellation( const OutputPatch< COMMON_POS_NORM_UV, 3 > patch, float3 uvw, float smoothness )
{
	const float4 pos = patch[ 0 ].Position * uvw.x + patch[ 1 ].Position * uvw.y + patch[ 2 ].Position * uvw.z;
	float3 output_pos = float3( 0.f, 0.f, 0.f );

	for ( int n = 0; n < 3; n++ )
	{
		const float distance = dot( patch[ n ].Position.xyz - pos.xyz, patch[ n ].Normal );
		output_pos += ( pos.xyz + patch[ n ].Normal * distance * smoothness ) * uvw[ n ];
	}

	return float4( output_pos, 1.f );
}
