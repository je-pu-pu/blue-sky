/**
 * 線を、ゆがんだ短い筆の列で描く（GeometryShaderCanvasTestScene）
 */
#include "common.hlsl"

COMMON_POS_COLOR vs_line_cube( COMMON_POS_COLOR input )
{
	COMMON_POS_COLOR output;

	output.Position = vs_common_wvp_pos_to_pos( input.Position );
	output.Color = input.Color;
	
	return output;
}

void add_point( inout TriangleStream<COMMON_POS_UV_COLOR> TriStream , in COMMON_POS_COLOR input, in float power, in float angle )
{
	const float screen_width = ScreenWidth;
	const float screen_height = ScreenHeight;
	const float screen_ratio = ( screen_height / screen_width );

    const float l = 0.1f * power;
	const float hw = l * 0.5f;
	const float hh = l * 0.5f;
	
	COMMON_POS_UV_COLOR output[ 4 ];
	
	const float w_original = input.Position.w;
	const float perspective_cancel_factor = 1.f; // 0.f .. 1.f
	
	if ( perspective_cancel_factor > 0.f )
	{
		input.Position /= input.Position.w * perspective_cancel_factor;		  
	}
	
	const float2x2 rot = float2x2 (
		cos( angle ), sin( angle ),
		-sin( angle ), cos( angle ) );
	
	// left top
	output[ 0 ].Position = input.Position + float4( mul( float2( -hw, -hh ), rot ), 0.f, 0.f ) * float4( screen_ratio, 1.f, 1.f, 1.f );
	output[ 0 ].TexCoord.xy = float2( 0.f, 1.f );

	// right top
	output[ 1 ].Position = input.Position + float4( mul( float2( +hw, -hh ), rot ), 0.f, 0.f ) * float4( screen_ratio, 1.f, 1.f, 1.f );
	output[ 1 ].TexCoord.xy = float2( 1.f, 1.f );

	// left bottom
	output[ 2 ].Position = input.Position + float4( mul( float2( -hw, +hh ), rot ), 0.f, 0.f ) * float4( screen_ratio, 1.f, 1.f, 1.f );
	output[ 2 ].TexCoord.xy = float2( 0.f, 0.f );

	// right bottom
	output[ 3 ].Position = input.Position + float4( mul( float2( +hw, +hh ), rot ), 0.f, 0.f ) * float4( screen_ratio, 1.f, 1.f, 1.f );
	output[ 3 ].TexCoord.xy = float2( 1.f, 0.f );

	for ( uint y = 0; y < 4; ++y )
	{
		if ( perspective_cancel_factor > 0.f )
		{
			output[ y ].Position *= w_original * perspective_cancel_factor;			 
		}
		
		output[ y ].Color = input.Color;
	}

	TriStream.Append( output[ 0 ] );
	TriStream.Append( output[ 2 ] );
	TriStream.Append( output[ 1 ] );
	TriStream.Append( output[ 3 ] );
	TriStream.RestartStrip();
}

static const int MaxVertexCount = 102;
static const int MaxPointCount = ( MaxVertexCount / 4 );

[maxvertexcount(102)]
void gs_line_cube( line COMMON_POS_COLOR input[2], inout TriangleStream<COMMON_POS_UV_COLOR> Stream, uint primitive_id : SV_PrimitiveID )
{
	input[ 0 ].Position /= input[ 0 ].Position.w;
	input[ 1 ].Position /= input[ 1 ].Position.w;
	
	COMMON_POS_COLOR v = input[ 0 ];
	
    const float direction_randomize_factor = 0.5f; // 0.1f; // 0.0025f; // 線の荒々しさ ( 線の方向のズレやすさ )
	
	float3 dp_original = ( ( input[ 1 ].Position - v.Position ) / MaxPointCount ).xyz;
	float dp_original_length = length( dp_original );
	float3 dp = dp_original;
	float4 dc = ( input[ 1 ].Color - v.Color ) / MaxPointCount;
	
	const float max_random_degree = 15.f; // 本来進むべき方向からのズレを何度まで許可するか？

	const float power_randomize_factor = 0.f; // 0.5f;
	const float min_power = 0.9f; // 0.5f;
	const float max_power = 1.1f; // 1.5f;
	
	float power = 1.f;
	
	const int bpm = 120;
	const int random_seed = round( Time * ( bpm / 60 ) * 4 );

	for ( int n = 0; n < MaxPointCount; n++ )
	{
		add_point( Stream, v, power, atan2( dp.y, dp.x ) );
		
		const float3 random_direction = normalize( float3( random( random_seed * primitive_id + n ) - 0.5f, random( random_seed + primitive_id + n ) - 0.5f, random( random_seed - primitive_id + n ) - 0.5f ) );
        dp += random_direction * direction_randomize_factor;
		dp *= power;
		
		// 線の進む距離を一定の範囲内に収める
		if ( length( dp ) < dp_original_length * 0.5f )
		{
			dp = normalize( dp ) * dp_original_length * 0.5f;
		}
		else if ( length( dp ) > dp_original_length * 1.5f )
		{
			dp = normalize( dp ) * dp_original_length * 1.5f;
		}
		
		// 線の方向が初期の方向からズレ過ぎたら正しい向きに直す
		if ( dot( normalize( dp_original ), normalize( dp ) ) < 1.f - ( max_random_degree / 90.f ) )
		{
			dp = ( ( input[ 1 ].Position - v.Position ) / ( MaxPointCount - n ) ).xyz;	// float4 → float3（以前は暗黙の切り捨てで警告が出ていた）
		}

		power *= 1.f + ( random( random_seed * primitive_id + n ) - 0.5f ) * power_randomize_factor;
		power = clamp( power, min_power, max_power );
		
		// dc *= power;
		
		v.Position += float4( dp, 0.f );
		v.Color += dc;
	}
}

float4 ps_line_cube( COMMON_POS_UV_COLOR input ) : SV_Target
{
	float4 output = pen_texture.Sample( texture_sampler, input.TexCoord ) * input.Color;

	if ( output.a <= 0.95f )
	{
		discard;
	}
	else
    {
        // output.a = 0.5f;
    }

	return output;
	// return input.Color;
}

BlendState LineCubeBlend
{
	BlendEnable[ 0 ] = True;
	
	SrcBlend = SRC_ALPHA;
	DestBlend = INV_SRC_ALPHA;
	
	// SrcBlend = ONE;
	// DestBlend = ONE;

	// AlphaToCoverageEnable = False;
};

TECHNIQUE_GEOMETRY( line_cube, vs_line_cube, gs_line_cube, ps_line_cube, LineCubeBlend, WriteDepth, Default )
