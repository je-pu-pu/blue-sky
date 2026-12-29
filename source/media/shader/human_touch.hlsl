/**
 * 2012 年の blue-sky-canvas-3d の筆（blue_sky::graphics::stroke::HumanTouchCanvas。シーン canvas_3d）
 *
 * 頂点 1 つ = 筆が続けて塗った区間 1 つ。当時は縁のくっきりした円を 1 画素おきに並べた。
 * 半径が一定の割合で変わる円を並べた跡は「両端の丸い、太さの変わる帯」なので、それを 1 枚の四角で描く
 */

cbuffer HumanTouchConstantBuffer : register( b7 )
{
	float2 HumanTouchScreen;	// 画面の大きさ（画素）
	float HumanTouchScale;		// 当時の 1 画素が、今の何画素か
	float HumanTouchPadding;
};

struct VS_HUMAN_TOUCH_INPUT
{
	float4 Position : POSITION;		// 始点・終点
	float2 Width    : PARAMS;		// 始点・終点の直径
	float4 Color    : COLOR;
};

struct GS_HUMAN_TOUCH_INPUT
{
	float4 Position : POSITION;
	float2 Radius   : PARAMS;
	float4 Color    : COLOR;
};

struct PS_HUMAN_TOUCH_INPUT
{
	float4 Position : SV_POSITION;
	noperspective float2 Uv : TEXCOORD0;		// 始点からの位置（画素。x : 終点の向き）
	nointerpolation float3 Shape : TEXCOORD1;	// 長さ・始点の半径・終点の半径（画素）
	nointerpolation float4 Color : COLOR0;
};

GS_HUMAN_TOUCH_INPUT vs_human_touch( VS_HUMAN_TOUCH_INPUT input )
{
	GS_HUMAN_TOUCH_INPUT output;

	output.Position = input.Position * HumanTouchScale;
	output.Radius = input.Width * ( HumanTouchScale * 0.5f );
	output.Color = input.Color;

	return output;
}

[maxvertexcount( 4 )]
void gs_human_touch( point GS_HUMAN_TOUCH_INPUT input[ 1 ], inout TriangleStream< PS_HUMAN_TOUCH_INPUT > stream )
{
	const float2 from = input[ 0 ].Position.xy;
	const float2 d = input[ 0 ].Position.zw - from;
	const float l = length( d );
	const float2 along = l > 0.001f ? d / l : float2( 1.f, 0.f );
	const float2 side = float2( -along.y, along.x );
	const float2 radius = input[ 0 ].Radius;
	const float half_width = max( radius.x, radius.y ) + 1.f;

	PS_HUMAN_TOUCH_INPUT output;
	output.Color = input[ 0 ].Color;
	output.Shape = float3( l, radius );

	[unroll]
	for ( uint n = 0; n < 4; ++n )
	{
		output.Uv = float2( ( n & 2 ) ? l + radius.y + 1.f : -radius.x - 1.f, ( n & 1 ) ? half_width : -half_width );

		const float2 p = from + along * output.Uv.x + side * output.Uv.y;
		output.Position = float4( p.x / HumanTouchScreen.x * 2.f - 1.f, 1.f - p.y / HumanTouchScreen.y * 2.f, 0.f, 1.f );

		stream.Append( output );
	}
}

float4 ps_human_touch( PS_HUMAN_TOUCH_INPUT input ) : SV_Target
{
	// いちばん近い円の縁までの距離（円の半径が変わる分、いちばん近い円は太い方へずれる）
	const float l = input.Shape.x;
	const float slope = l > 0.001f ? ( input.Shape.z - input.Shape.y ) / l : 0.f;
	const float y = abs( input.Uv.y );
	const float t = clamp( input.Uv.x + y * slope / sqrt( max( 1.f - slope * slope, 0.01f ) ), 0.f, l );
	const float edge = length( float2( input.Uv.x - t, y ) ) - ( input.Shape.y + slope * t );

	const float alpha = saturate( 0.5f - edge );
	clip( alpha - 0.004f );

	return float4( input.Color.rgb, input.Color.a * alpha );
}

technique11 human_touch
{
	pass main
	{
		SetBlendState( Blend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( NoDepthTest, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_4_0, vs_human_touch() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( CompileShader( gs_4_0, gs_human_touch() ) );
		SetPixelShader( CompileShader( ps_4_0, ps_human_touch() ) );

		RASTERIZERSTATE = Debug;
	}
}
