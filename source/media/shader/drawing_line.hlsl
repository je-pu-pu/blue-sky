COMMON_POS_COLOR vs_drawing_line( COMMON_POS_COLOR input, uint vertex_id : SV_VertexID )
{
	COMMON_POS_COLOR output;

	output.Position = common_wvp_pos( input.Position );
	output.Color = input.Color + ObjectColor;

	// 色を変動させる
	static const float color_random_range = 0.1f;

	// 頂点ごとに色を揺らす（無効にしてある。vertex_id が描画ごとに変わることがあり色がちらつくため。使うなら線の頂点に変わらない番号を持たせる）
	if ( false )
	{
		output.Color.r += ( ( ( uint( Time *  5 ) + vertex_id ) % 8 ) / 4.f - 1.f ) * color_random_range;
		output.Color.g += ( ( ( uint( Time * 15 ) + vertex_id ) % 8 ) / 4.f - 1.f ) * color_random_range;
		output.Color.b += ( ( ( uint( Time * 25 ) + vertex_id ) % 8 ) / 4.f - 1.f ) * color_random_range;
		// output.Color.a -= ( ( uint( Time * 5 ) + vertex_id ) % 8 ) / 8.f * 0.5f;
	}

	// ぶらす
	if ( false )
	{
		float a = ( vertex_id ) / 10.f + Time * 10.f;
		output.Position.x += cos( vertex_id + a ) * 0.01f;
		output.Position.y += sin( vertex_id + Time % 10 / 10 ) * 0.01f;
	}

	return output;
}

/**
 * vs_drawing_line の、同じモデルの物体をまとめて描く版（物体ごとの world・色を object_instance.hlsl から読む）
 *
 * vs_drawing_line の使っている計算（色を揺らす・ぶらすは無効にしてある）と同じ
 */
COMMON_POS_COLOR vs_drawing_line_instanced( COMMON_POS_COLOR input, uint instance_id : SV_InstanceID )
{
	const ObjectInstanceData object = get_object_instance( instance_id );

	COMMON_POS_COLOR output;

	output.Position = common_wvp_pos_w( input.Position, object.World );
	output.Color = input.Color + object.Color;

	return output;
}

/**
 * 手書き風の線を生成する
 *
 * input  : 0----------1
 *
 * output : 0----------2
 *          |          |
 *          1----------3
 *
 * get_drawing_line_common() と同じ形を作る（get_drawing_line_common() は線が崩れることがあるため、共通化はそれを確かめてから）
 */
[maxvertexcount(4)]
void gs_drawing_line( line COMMON_POS_COLOR input[2], inout TriangleStream<COMMON_POS_UV_COLOR> Stream, uint primitive_id : SV_PrimitiveID )
{
	static const uint input_vertex_count = 2;
	static const uint output_vertex_count = 4;

	const float screen_width = ScreenWidth;
	const float screen_height = ScreenHeight;
	const float screen_ratio = ( screen_height / screen_width );

	static const float z_offset = -0.00001f;
	
	[unroll]
	for ( uint n = 0; n < input_vertex_count; n++ )
	{
		input[ n ].Position.z += z_offset;
		input[ n ].Position.xyz /= input[ n ].Position.w;
	}

	static const float LineTextureSize = 1024.f;
	
	static const float DrawingAccentPower = 1.5f;
	static const float DrawingAccentScale = 10.f;
	
	struct line_config
	{
		float v_offset;
		float line_width;
		uint  pattern_count;
	};

	static const line_config line_configs[ 6 ]= 
	{
		{   0.f, 32.f, 3 },
		{ 128.f, 32.f, 3 },
		{ 256.f, 64.f, 4 },
		{ 512.f, 64.f, 4 },
		{ 768.f, 64.f, 4 },
		{  96.f,  1.f, 1 },
	};

	static const uint line_config_index = LineType;

	const float line_width_pixels = line_configs[ line_config_index ].line_width;
	const float line_width_scale = 0.5f + pow( abs( DrawingAccent ), DrawingAccentPower ) * DrawingAccentScale;
	
	float line_width = line_width_pixels * line_width_scale / screen_height;

	const float line_v_width = line_width_pixels / LineTextureSize;
	const float line_v_offset = line_configs[ line_config_index ].v_offset / LineTextureSize;

	// 更新パターン数
	const int pattern_count = line_configs[ line_config_index ].pattern_count;

	{
		uint n = 0;
		uint m = 1;

		float ly = ( input[ m ].Position.y * screen_ratio ) - ( input[ n ].Position.y * screen_ratio );
		float lx = input[ m ].Position.x - input[ n ].Position.x;
		
		uint redraw_seed = uint( Time * 5.f ) + primitive_id;

		float line_index = ( uint( Time + primitive_id % 10 / 10.f ) + primitive_id ) % pattern_count; // 全ての線がばらばらのタイミングで更新される
		// float line_index = redraw_seed % pattern_count; // 全ての線が統一されたタイミングで更新される
		float line_v_origin = line_v_offset + ( line_index * line_v_width );

		float line_u_origin = ( redraw_seed ) * 0.1f;
		/// float line_length_ratio = 1.f; // 

		float line_length = length( float2( lx, ly ) );
		float line_length_ratio = line_length / length( float2( 1.f, 1.f ) );

		line_width = min( line_width, line_length ); // 線の長さが短い場合に線の幅が太くならないようにする

		// 線の向きを 90 度回転させた角度
		const float line_width_angle = atan2( ly, lx ) + Pi / 2.f;

		float dx = cos( line_width_angle ) * line_width * screen_ratio;
		float dy = sin( line_width_angle ) * line_width;

		COMMON_POS_UV_COLOR output[ 4 ];

		/**
		 * 1----------------------------------------3
		 * |                                        |
		 * 0----------------------------------------2
		 */
		output[ 0 ].Position = input[ n ].Position + float4( -dx, -dy, 0.f, 0.f );
		output[ 0 ].TexCoord = float2( line_u_origin, line_v_origin );
		output[ 0 ].Color = input[ 0 ].Color;

		output[ 1 ].Position = input[ n ].Position + float4( +dx, +dy, 0.f, 0.f );
		output[ 1 ].TexCoord = float2( line_u_origin, line_v_origin + line_v_width );
		output[ 1 ].Color = input[ 0 ].Color;

		output[ 2 ].Position = input[ m ].Position + float4( -dx, -dy, 0.f, 0.f );
		output[ 2 ].TexCoord = float2( line_u_origin + line_length_ratio, line_v_origin );
		output[ 2 ].Color = input[ 1 ].Color;

		output[ 3 ].Position = input[ m ].Position + float4( +dx, +dy, 0.f, 0.f );
		output[ 3 ].TexCoord = float2( line_u_origin + line_length_ratio, line_v_origin + line_v_width );
		output[ 3 ].Color = input[ 1 ].Color;

		for ( uint x = 0; x < output_vertex_count; ++x )
		{
			output[ x ].Position.xyz *= output[ x ].Position.w;
			Stream.Append( output[ x ] );
		}

		Stream.RestartStrip();
	}
}

float4 ps_drawing_line( COMMON_POS_UV_COLOR input ) : SV_Target
{
	return ( line_texture.Sample( u_wrap_texture_sampler, input.TexCoord ) + input.Color ); // * float4( 1.f, 1.f, 1.f, 0.5f );
}

/**
 * デバッグ用ラスタライザ
 *
 */
RasterizerState Debug
{
	// CullMode = Front;
	// CullMode = BACK;
	CullMode = NONE; // 背面カリングを行わない
	MultisampleEnable = True;
};

technique11 drawing_line
{
	pass main
	{
		SetBlendState( Blend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( NoWriteDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_4_0, vs_drawing_line() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( CompileShader( gs_4_0, gs_drawing_line() ) );
		SetPixelShader( CompileShader( ps_4_0, ps_drawing_line() ) );

		RASTERIZERSTATE = Default;
	}
}

// 手書き風の線（同じモデルの物体をまとめて描く版。頂点シェーダーのほかは drawing_line と同じ）。
// 幾何シェーダーの SV_PrimitiveID はインスタンスごとに 0 から数え直すので、線の揺れ方は 1 個ずつ描いたときと同じ
technique11 drawing_line_instanced
{
	pass main
	{
		SetBlendState( Blend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( NoWriteDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_4_0, vs_drawing_line_instanced() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( CompileShader( gs_4_0, gs_drawing_line() ) );
		SetPixelShader( CompileShader( ps_4_0, ps_drawing_line() ) );

		RASTERIZERSTATE = Default;
	}
}
