/**
 * 手描き風の表現の実験（鉛筆・インク・水彩）
 *
 * t0 : 物体・線・背景を描いた色（source_texture）
 * t1 : 法線と深度（main.fx の normal_depth。rgb : ビュー空間の法線、a : ビュー空間の深度。何も描いていない所は 0）
 *
 * 塗り : 「同じ面の中だけを広くぼかす」（法線と深度が近い所だけを混ぜる）ことで、面の中の細かい模様（写真のテクスチャ）を消し、
 *        面ごとのおおまかな色を作る。手描きでは面を 1 つの色で塗るので
 * 揺れ（ボイリング）: 経過時間を 1 秒 BoilFps 回に間引いた番号から乱数の種を作り、線のゆがみ・斜線・にじみの模様をその種で決める。
 *        手描きのアニメのように、コマが替わるたびに描き直されたように揺れ、コマの間は止まる
 */

cbuffer StyleConstantBuffer : register( b0 )
{
	float StyleMode;			// 0 : 鉛筆・ペンの線画に薄い塗り、1 : インクの線と平らな塗り、2 : 水彩
	float StyleBoilFps;			// 1 秒に描き直す回数（0 なら揺らさない）
	float StyleBoilAmount;		// 揺れの大きさ
	float StyleLineWidth;		// 線の太さ（画素）
	float StyleLineStrength;	// 線の濃さ
	float StyleDepthThreshold;	// 輪郭とみなす深度の差（割合）
	float StyleNormalThreshold;	// 折れ目とみなす法線の差
	float StyleColorEdge;		// 元の模様の明るさの差から拾う線の濃さ
	float StyleFillStrength;	// 塗りの濃さ
	float StyleHatchSpacing;	// 斜線の間隔（画素）
	float StyleHatchStrength;	// 斜線の濃さ
	float StyleRegionRadius;	// 面の色を作るためにぼかす範囲（画素）
	float StyleLevels;			// 陰の段の数（インク）
	float StyleBleed;			// にじみのずれ（画素。水彩）
	float StyleEdgeDarken;		// 輪郭に絵の具がたまる濃さ（水彩）
	float StyleGranulation;		// 紙の目に絵の具が沈む粒の濃さ（水彩）
	float StyleDetail;			// 元の細かい模様をどれだけ残すか
	float StyleSaturation;		// 彩度
	float StyleToneBias;		// 陰の寄せ方（+ で暗く、- で明るく）
	float StylePaperGrain;		// 紙の目の濃さ
	float StylePaperWhite;		// 塗りの隙間に紙の白をどれだけ見せるか（鉛筆。0 なら見せず、筆の跡は同じ色の明暗だけで付ける）
};

Texture2D style_normal_depth : register( t1 );

static const float3 STYLE_LUMA = float3( 0.299f, 0.587f, 0.114f );
static const float STYLE_FAR = 100000.f;
static const float3 STYLE_PAPER = float3( 0.965f, 0.953f, 0.918f );

// ---------------------------------------------------------------- 乱数・ノイズ

float style_hash12( float2 p )
{
	float3 p3 = frac( float3( p.x, p.y, p.x ) * 0.1031f );
	p3 += dot( p3, p3.yzx + 33.33f );
	return frac( ( p3.x + p3.y ) * p3.z );
}

float style_value_noise( float2 p )
{
	const float2 i = floor( p );
	const float2 f = frac( p );
	const float2 u = f * f * ( 3.f - 2.f * f );

	const float a = style_hash12( i );
	const float b = style_hash12( i + float2( 1.f, 0.f ) );
	const float c = style_hash12( i + float2( 0.f, 1.f ) );
	const float d = style_hash12( i + float2( 1.f, 1.f ) );

	return lerp( lerp( a, b, u.x ), lerp( c, d, u.x ), u.y );
}

float style_fbm( float2 p )
{
	float v = 0.f;
	float a = 0.5f;

	[unroll]
	for ( int i = 0; i < 4; ++i )
	{
		v += style_value_noise( p ) * a;
		p = p * 2.03f + 17.17f;
		a *= 0.5f;
	}

	return v / 0.9375f;
}

/// 今のコマの乱数の種（コマが替わるたびに変わる）
float2 style_boil_seed()
{
	const float frame = StyleBoilFps > 0.f ? floor( Time * StyleBoilFps ) : 0.f;
	return float2( style_hash12( float2( frame, 1.7f ) ), style_hash12( float2( frame, 9.1f ) ) ) * 97.f;
}

/// なめらかなゆがみ（scale : 模様の大きさ（画素）、amount : ずれの大きさ（画素））
float2 style_wobble( float2 px, float2 seed, float scale, float amount )
{
	const float2 p = px / scale + seed;
	return ( float2( style_value_noise( p ), style_value_noise( p + 31.7f ) ) - 0.5f ) * 2.f * amount;
}

// ---------------------------------------------------------------- 読む

int2 style_size()
{
	uint w, h;
	source_texture.GetDimensions( w, h );
	return int2( w, h );
}

float3 style_color_at( float2 px )
{
	const int2 c = clamp( int2( px ), int2( 0, 0 ), style_size() - 1 );
	return source_texture.Load( int3( c, 0 ) ).rgb;
}

/// 法線と深度（何も描いていない所は、遠くにある前向きの面として扱う）
float4 style_normal_depth_at( float2 px )
{
	const int2 c = clamp( int2( px ), int2( 0, 0 ), style_size() - 1 );
	float4 v = style_normal_depth.Load( int3( c, 0 ) );

	if ( abs( v.a ) < 0.0001f )
	{
		return float4( 0.f, 0.f, -1.f, STYLE_FAR );
	}

	return float4( normalize( v.rgb ), abs( v.a ) );
}

float style_luma( float3 c )
{
	return dot( c, STYLE_LUMA );
}

float3 style_saturate_color( float3 c, float amount )
{
	const float l = style_luma( c );
	return saturate( lerp( float3( l, l, l ), c, amount ) );
}

/// 光の当たり方（1 : 明るい、0 : 暗い。main.fx の陰の式と同じ向き）。何も描いていない所は 1
float style_light( float4 nd )
{
	if ( nd.a >= STYLE_FAR )
	{
		return 1.f;
	}

	const float3 light = normalize( mul( float4( Light.xyz, 0.f ), View ).xyz );
	return 0.5f - 0.5f * dot( nd.rgb, light );
}

/// 紙の目
float style_paper_grain( float2 px )
{
	return ( style_fbm( px * 0.45f ) - 0.5f ) * 0.6f + ( style_value_noise( px * 1.3f ) - 0.5f ) * 0.4f;
}

// ---------------------------------------------------------------- 線

/// 輪郭と折れ目（0〜1）。周り 8 方向の深度と法線の差を見る
float style_geometry_edge( float2 px, float width )
{
	const float4 c = style_normal_depth_at( px );

	float depth_edge = 0.f;
	float normal_edge = 0.f;

	static const float2 directions[ 8 ] = {
		float2( 1.f, 0.f ), float2( -1.f, 0.f ), float2( 0.f, 1.f ), float2( 0.f, -1.f ),
		float2( 0.7071f, 0.7071f ), float2( -0.7071f, 0.7071f ), float2( 0.7071f, -0.7071f ), float2( -0.7071f, -0.7071f ),
	};

	[unroll]
	for ( int i = 0; i < 8; ++i )
	{
		const float4 n = style_normal_depth_at( px + directions[ i ] * width );

		depth_edge = max( depth_edge, abs( n.a - c.a ) / min( n.a, c.a ) );
		normal_edge = max( normal_edge, 1.f - dot( n.rgb, c.rgb ) );
	}

	return max(
		smoothstep( StyleDepthThreshold, StyleDepthThreshold * 2.f, depth_edge ),
		smoothstep( StyleNormalThreshold, StyleNormalThreshold * 2.f, normal_edge ) );
}

/// 元の模様の明るさの差（Sobel）から拾う線
float style_color_edge( float2 px )
{
	const float tl = style_luma( style_color_at( px + float2( -1.f, -1.f ) ) );
	const float t  = style_luma( style_color_at( px + float2(  0.f, -1.f ) ) );
	const float tr = style_luma( style_color_at( px + float2(  1.f, -1.f ) ) );
	const float l  = style_luma( style_color_at( px + float2( -1.f,  0.f ) ) );
	const float r  = style_luma( style_color_at( px + float2(  1.f,  0.f ) ) );
	const float bl = style_luma( style_color_at( px + float2( -1.f,  1.f ) ) );
	const float b  = style_luma( style_color_at( px + float2(  0.f,  1.f ) ) );
	const float br = style_luma( style_color_at( px + float2(  1.f,  1.f ) ) );

	const float gx = ( tr + 2.f * r + br ) - ( tl + 2.f * l + bl );
	const float gy = ( bl + 2.f * b + br ) - ( tl + 2.f * t + tr );

	return smoothstep( 0.15f, 0.5f, length( float2( gx, gy ) ) );
}

// ---------------------------------------------------------------- 塗り

/// 面の色 : 法線と深度が近い所（同じ面）だけを、半径 radius の円の中で混ぜる（Vogel の円盤に 32 点）
float3 style_region_color( float2 px, float radius, float rotation )
{
	const float4 c = style_normal_depth_at( px );

	float3 sum = style_color_at( px );
	float weight_sum = 1.f;

	static const int SAMPLES = 32;

	[loop]
	for ( int i = 0; i < SAMPLES; ++i )
	{
		const float r = sqrt( ( i + 0.5f ) / SAMPLES ) * radius;
		const float a = i * 2.39996f + rotation;
		const float2 p = px + float2( cos( a ), sin( a ) ) * r;

		const float4 n = style_normal_depth_at( p );
		const float same_normal = smoothstep( 0.85f, 0.97f, dot( n.rgb, c.rgb ) );
		const float same_depth = 1.f - smoothstep( 0.08f, 0.2f, abs( n.a - c.a ) / min( n.a, c.a ) );
		const float w = same_normal * same_depth;

		sum += style_color_at( p ) * w;
		weight_sum += w;
	}

	return sum / weight_sum;
}

/// 筆の跡（-1〜1）。面の向きに沿った細長い模様（length : 筆の長さ、width : 筆の幅（画素））。ぼかした塗りを「塗った跡」に見せる
float style_brush_strokes( float2 px, float4 nd, float2 seed, float length, float width )
{
	// 面の向き（法線の画面上の向き）に直角な向きへ筆を動かす。前を向いた面（壁の正面など）は斜めに
	float2 n = nd.rgb.xy;
	const float angle = dot( n, n ) > 0.04f ? atan2( n.y, n.x ) + 1.5708f : 0.6f;

	const float2 d = float2( cos( angle ), sin( angle ) );
	const float2 p = float2( -d.y, d.x );
	const float2 q = float2( dot( px, d ) / length, dot( px, p ) / width ) + seed * 0.37f;

	return ( style_value_noise( q ) * 0.65f + style_value_noise( q * float2( 2.1f, 2.7f ) + 5.3f ) * 0.35f - 0.5f ) * 2.f;
}

/// 斜線 1 層（angle : 向き（ラジアン）。返す値は線の濃さ 0〜1）
float style_hatch( float2 px, float2 seed, float angle, float spacing )
{
	const float2 d = float2( cos( angle ), sin( angle ) );
	const float2 p = float2( -d.y, d.x );
	const float2 w = px + style_wobble( px, seed, 50.f, 2.5f * StyleBoilAmount );

	const float t = dot( w, d ) / spacing + seed.x * 0.13f;
	const float distance_to_line = abs( frac( t ) - 0.5f );
	float line_value = 1.f - smoothstep( 0.05f, 0.17f, distance_to_line );

	// 一本ずつ長さで途切れさせる（手で引いた線のまとまり）
	const float segment = style_value_noise( float2( floor( t ) * 7.31f, dot( w, p ) / ( spacing * 7.f ) ) + seed );
	line_value *= smoothstep( 0.22f, 0.42f, segment );

	// 鉛筆の粒
	line_value *= 0.55f + 0.45f * style_value_noise( px * 0.9f + seed * 3.f );

	return line_value;
}

// ---------------------------------------------------------------- 3 つの表現

float3 style_pencil( float2 px, float2 seed )
{
	const float3 original = style_color_at( px );
	const float4 nd = style_normal_depth_at( px );
	const float3 region = style_region_color( px, StyleRegionRadius, seed.x );
	const float3 color = lerp( region, original, StyleDetail );

	const float3 paper = STYLE_PAPER * ( 1.f + style_paper_grain( px ) * 0.06f * StylePaperGrain );

	// 塗り : 紙の上に、面の色を色鉛筆で薄く置く（筆の跡で、濃さにむらを付ける）
	const float strokes = style_brush_strokes( px, nd, seed, 26.f, 3.f );
	// 筆の跡は、紙の白との差ではなく、同じ色の明暗で付ける（紙の白を混ぜると絵の全体が白っぽくなるため。
	// strokes は 0 を中心に振れるので、平均の明るさは変わらない）。塗りが薄いほど（StyleFillStrength が小さいほど）むらが大きい
	const float3 fill = style_saturate_color( color, StyleSaturation );
	const float grain = 1.f + style_paper_grain( px ) * 0.12f * StylePaperGrain;
	const float coverage = saturate( StyleFillStrength * ( 1.f + strokes * 0.35f ) );
	const float unevenness = ( 1.f - StyleFillStrength ) * 1.6f * ( 1.f - 0.8f * style_luma( fill ) );	// 明るい面ほど穏やかに（強いと石のようにごつごつする）
	float3 c = fill * 1.08f * ( 1.f + strokes * unevenness );	// 1.08 : 斜線と線で暗くなる分を補う
	c = saturate( lerp( c, paper, ( 1.f - coverage ) * StylePaperWhite ) * grain );

	// 斜線 : 面の色の暗さと、面の向きの陰で濃さを決める（細かい模様では決めない）
	// （細部を残すとき（detail が大きいとき）は、元の画素の明るさも使う : 目地などの暗い所に斜線が入る）
	const float darkness = saturate( ( 1.f - style_luma( color ) ) * 0.8f + ( 1.f - style_light( nd ) ) * 0.7f - 0.45f + StyleToneBias );

	const float spacing = max( StyleHatchSpacing, 2.f );
	float hatch = style_hatch( px, seed, 0.785f, spacing ) * smoothstep( 0.15f, 0.25f, darkness );
	hatch = max( hatch, style_hatch( px, seed + 11.f, 2.356f, spacing * 1.1f ) * smoothstep( 0.42f, 0.52f, darkness ) );
	hatch = max( hatch, style_hatch( px, seed + 23.f, 0.26f, spacing * 0.9f ) * smoothstep( 0.68f, 0.78f, darkness ) );

	// 鉛筆の色 : その場所の色を暗くした色（固定の灰色だと、暗い所では逆に明るく浮くため）
	const float3 graphite = min( fill * 0.35f, float3( 0.17f, 0.17f, 0.2f ) );
	c = lerp( c, graphite, hatch * StyleHatchStrength * 0.6f );

	// 線 : 輪郭・折れ目と、元の模様の線（ゆらして、粒を付ける）
	const float2 q = px + style_wobble( px, seed, 60.f, 1.5f * StyleBoilAmount );
	float line_value = max( style_geometry_edge( q, StyleLineWidth ), style_color_edge( q ) * StyleColorEdge );
	line_value *= 0.55f + 0.45f * style_value_noise( px * 0.8f + seed * 5.f );

	return lerp( c, graphite, saturate( line_value ) * StyleLineStrength );
}

float3 style_ink( float2 px, float2 seed )
{
	const float4 nd = style_normal_depth_at( px );

	// 塗り : 面の色を平らに。陰は面の向きで段にする
	// （面の色の明るさを段にするのは、やめた。残った細かい模様の名残が、しみのようなむらになったため）
	float3 flat = style_region_color( px, StyleRegionRadius, 0.f );
	flat = lerp( flat, style_color_at( px ), StyleDetail );
	flat = style_saturate_color( flat * 1.15f, StyleSaturation );

	// 細部を残すときは、元の模様の明るさを段にして（漫画の色の付け方）、写真らしさを消す
	const float flat_luma = style_luma( flat );
	const float stepped_luma = ( floor( flat_luma * 5.f ) + 0.6f ) / 5.f;
	flat *= lerp( 1.f, stepped_luma / max( flat_luma, 0.02f ), StyleDetail );

	const float levels = max( StyleLevels, 2.f );
	const float light = saturate( style_light( nd ) - StyleToneBias );
	const float band = ( floor( light * levels ) + 1.f ) / levels;
	flat *= lerp( 0.6f, 1.f, band );

	// 平らな塗りに、ごく弱い筆の跡
	flat *= 1.f + style_brush_strokes( px, nd, seed, 40.f, 6.f ) * 0.04f;

	// 線 : 太さを場所で変え、はっきり描く
	const float width = StyleLineWidth * ( 0.6f + 1.1f * style_value_noise( px / 90.f + seed ) );
	const float2 q = px + style_wobble( px, seed, 80.f, 1.2f * StyleBoilAmount );
	float line_value = smoothstep( 0.35f, 0.6f, style_geometry_edge( q, width ) );
	line_value = max( line_value, smoothstep( 0.4f, 0.7f, style_color_edge( q ) ) * StyleColorEdge );

	float3 c = lerp( saturate( flat ), float3( 0.06f, 0.05f, 0.07f ), line_value * StyleLineStrength );

	return c * ( 1.f + style_paper_grain( px ) * 0.05f * StylePaperGrain );
}

float3 style_watercolor( float2 px, float2 seed )
{
	// にじみ : 塗りの場所をゆがめてずらす（大きなゆがみは止めておき、小さなゆがみだけコマごとに変える）
	const float2 q = px + style_wobble( px, float2( 3.1f, 7.7f ), 110.f, StyleBleed ) + style_wobble( px, seed, 35.f, StyleBleed * 0.3f * StyleBoilAmount );
	const float4 nd = style_normal_depth_at( q );

	float3 pigment = style_region_color( q, StyleRegionRadius, seed.y );
	pigment = lerp( pigment, style_color_at( q ), StyleDetail );
	pigment = style_saturate_color( pigment, StyleSaturation );

	// 面の向きの陰を、薄い重ね塗りとして
	pigment *= lerp( 0.72f, 1.f, saturate( style_light( nd ) - StyleToneBias ) );

	// 透明な絵の具を白い紙に重ねる : 絵の具を明るくしてから重ね、紙の白を透かす（濁らせない）
	pigment = pow( saturate( pigment ), 0.75f );

	const float3 paper = STYLE_PAPER * ( 1.f + style_paper_grain( px ) * 0.05f * StylePaperGrain );
	const float strokes = style_brush_strokes( q, nd, seed * 0.2f, 90.f, 22.f );
	float3 c = paper * ( 1.f - ( 1.f - pigment ) * saturate( StyleFillStrength * ( 1.f + strokes * 0.12f ) ) );

	// 絵の具の濃さのむら（大きな模様。水が乾くときにできる、にじみの輪）
	const float density = style_fbm( px / 180.f + seed * 0.05f );
	c = pow( saturate( c ), 1.f + 0.4f * ( density - 0.5f ) );

	// 輪郭に絵の具がたまる（乾いた縁）: 細い濃い縁と、その内側の少し広い縁
	const float rim = style_geometry_edge( q, 2.f );
	const float wide_rim = style_geometry_edge( q, 6.f );
	c *= 1.f - StyleEdgeDarken * ( 0.35f * rim + 0.12f * wide_rim );

	// 紙の目に沈む粒（暗い所ほど目立つ）
	const float granule = style_value_noise( px * 0.55f ) * 0.6f + style_value_noise( px * 1.7f ) * 0.4f;
	c *= 1.f - StyleGranulation * ( granule - 0.5f ) * ( 1.f - style_luma( c ) ) * 0.9f;

	// 下書きの鉛筆の線（薄く）
	const float2 r = px + style_wobble( px, seed, 60.f, 1.2f * StyleBoilAmount );
	const float under = max( style_geometry_edge( r, 1.f ), style_color_edge( r ) * StyleColorEdge ) * ( 0.5f + 0.5f * style_value_noise( px * 0.8f + seed ) );
	c = lerp( c, c * 0.45f, under * StyleLineStrength * 0.5f );

	return saturate( c );
}

float4 ps_post_effect_style( COMMON_POS_UV input ) : SV_Target
{
	const float2 px = input.Position.xy;
	const float2 seed = style_boil_seed();

	float3 c;

	if ( StyleMode < 0.5f )
	{
		c = style_pencil( px, seed );
	}
	else if ( StyleMode < 1.5f )
	{
		c = style_ink( px, seed );
	}
	else
	{
		c = style_watercolor( px, seed );
	}

	return float4( c, 1.f );
}

technique11 post_effect_style
{
	pass main
	{
		SetDepthStencilState( NoDepthTest, 0xFFFFFFFF );
		SetVertexShader( CompileShader( vs_4_0, vs_post_effect() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_post_effect_style() ) );

		RASTERIZERSTATE = Default;
	}
}
