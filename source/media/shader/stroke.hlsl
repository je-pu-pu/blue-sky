/**
 * 筆を 1 本ずつ帯で描く（手描き風の表現の実験。blue_sky::graphics::stroke::StrokeRenderer）
 *
 * 頂点 1 つ = 筆 1 本（blue_sky::graphics::stroke::Stroke）。頂点シェーダーで「今の距離に合う太さの筆か・見えているか」を決めて
 * 色を元の絵から拾い、幾何シェーダーで曲がった帯にし、ピクセルシェーダーで毛の筋と端のかすれを付ける。
 *
 * t0 : 元の絵（物体・線・背景を描いた色）、t1 : 法線と深度（post_effect/style.hlsl と同じ）
 *
 * 手の遅れ : 視点をばねで追いかける「手」が 4 本あり（HandCamera）、筆ごとに受け持つ手が違う。帯の頂点を、今の視点と手の視点の
 * 両方で置き、その間に描く。手が視点に追いつけば、ぴったり元の場所に戻る
 */

static const int STROKE_HAND_COUNT = 4;

cbuffer StrokeConstantBuffer : register( b7 )
{
	row_major matrix StrokeHandView[ STROKE_HAND_COUNT ];
	row_major matrix StrokeReproject;	// 今の視点のビュー空間 → 前のフレームの視点のビュー空間（水彩 : 前のフレームの絵の具を引き寄せる）
	float StrokeWidth;			// 細かい方の筆の幅（画素）
	float StrokeLag;			// 手の遅れの強さ（0 なら遅れない、1 で手の視点どおり）
	float StrokeMaxShift;		// 遅れでずれる長さの上限（画素）
	float StrokeBoil;			// コマごとの描き直しのずれ（画素）
	float StrokeBoilRate;		// 1 秒に描き直す回数
	float StrokeLineSize;		// 輪郭の線の太さ（画素）
	float StrokeLineDarkness;	// 輪郭の線の濃さ
	float StrokeDry;			// 毛の筋・かすれの強さ
	float StrokeColorJitter;	// 筆ごとの色のむら
	float StrokeVividness;		// 彩度
	float2 StrokeScreen;		// 画面の大きさ（画素。幾何シェーダーにはテクスチャを結ばないので、定数で渡す）
	float StrokeGrass;			// 上を向いた緑の面の筆のうち、草として立てる割合
	float StrokeOvershoot;		// 輪郭の線のうち、終点を通り過ぎて走りすぎる割合
	float StrokeOvershootSize;	// 走りすぎて描く弧の大きさ（画素）
	float StrokeFillOvershoot;	// 面を塗る筆の走りすぎ（走りすぎる筆のうち、描く割合）
	float StrokeBeatStrength;	// 曲の拍に反応する強さ（0 なら反応しない。拍の進み具合は BeatProgress : 拍の頭で 1、次の拍へ向けて 0）
	float StrokeBeatCount;		// これまでに来た拍の数
	float StrokeDrawing;		// コマの番号（輪郭の線と丸まる筆を、コマごとに描き直す。拍が来た瞬間にも進む）
	float StrokeWild;			// そのコマを描く荒さ（コマが始まったときの拍の強さ。コマの間は変えない）
	float StrokeMedium;			// 絵の具（0 : 不透明に塗り重ねる、1 : 水彩のように半透明に重ね、にじませる）
	float StrokeWatercolorOpacity;	// 水彩 : 筆 1 本の濃さ
	float StrokeWatercolorBleed;	// 水彩 : にじみの強さ
	float StrokeWatercolorWash;		// 水彩 : 下塗りの濃さ
	float StrokeWatercolorDetail;	// 水彩 : 細かい書き込み（元の絵の模様の線・暗い所の斜線）の強さ
	float StrokeWatercolorFlow;		// 水彩 : にじみで色が混ざる強さ（0 なら混ざらない）
	float StrokeWatercolorPool;		// 水彩 : にじみの先に絵の具がたまって濃くなる強さ
	float StrokeWatercolorFillRatio;	// 水彩 : 面を塗る筆のうち、描く割合（少ないほど 1 本を大きく描く）
	float StrokeRepaint;			// 水彩 : このフレームに絵の具を置き直すか（0 : 流すだけ、1 : 拍が来た（いくつかの場所で一斉に置き足す）、2 : 一から置く）
	float StrokeDeltaTime;			// 水彩 : 前のフレームからの秒数
	float StrokeFlowSpeed;			// 水彩 : 絵の具が流れる速さ（画素 / 1 回の計算）
	float StrokeBleedDuration;		// 水彩 : 置いてから乾くまでの秒数
	float StrokeBleedPeriod;		// 水彩 : 場所ごとに絵の具を置き足す周期（秒。始まる時刻は場所ごとにずらす）
	float StrokeDryness;			// 水彩 : 置いてからの乾き具合（表示用）
	float StrokeFlowStep;			// 水彩 : 1 フレームの中の何回目の計算か
	float StrokeFlowPadding;
};

/**
 * そのコマを描く荒さ。拍の頭で始まったコマほど大きい。コマの間は変えない
 *
 * 手で描くアニメーションは、コマごとに描き直すので形は毎回別物になる。同じ形を少しずつ縮めると計算で動かしているのが見えるので、
 * 拍は「そのコマをどれだけ大きく荒く描くか」にだけ使い、形そのものはコマごとに選び直す（stroke_drawing）
 */
float stroke_beat_wild()
{
	return StrokeWild * StrokeBeatStrength;
}

/// コマの番号（輪郭の線と丸まる筆の描き直し）。1 秒に StrokeBoilRate コマ進み、拍が来た瞬間にも次のコマへ進む
float stroke_drawing()
{
	return StrokeDrawing;
}

/// 描き直しの番号。時間で 1 秒に StrokeBoilRate 回進む
float stroke_boil_frame()
{
	return floor( Time * StrokeBoilRate );
}

/// 丸まる筆の形を決める種。コマごとに変わる（曲がる向き・角度・弧の大きさを、コマごとに描き直す）
float stroke_curl_seed( float seed )
{
	return StrokeBeatStrength > 0.f ? frac( seed + stroke_drawing() * 0.6180339f ) : seed;
}

struct VS_STROKE_INPUT
{
	float3 Position  : POSITION;
	float4 Normal    : NORMAL0;
	float4 Direction : DIRECTION;
	float4 Params    : PARAMS;		// 長さの半分・幅の半分・種・種類
};

struct GS_STROKE_INPUT
{
	float3 Center : POSITION0;		// ビュー空間（今の視点）
	float3 Along  : POSITION1;		// 筆を動かす向き × 長さの半分
	float4 Side   : POSITION2;		// 横 × 幅の半分。w : 近くて太すぎる筆を、縦横いくつに分けるか（0 なら分けない、-1 なら草、-2 なら走りすぎる筆）
	float4 Color  : COLOR0;			// a : 輪郭の線なら 1
	float4 Params : TEXCOORD0;		// 種・出す度合い（0 なら描かない）・手の番号・重なりの順
};

struct PS_STROKE_INPUT
{
	float4 Position : SV_POSITION;
	float4 Color    : COLOR0;
	noperspective float4 Uv    : TEXCOORD0;		// 長さの向き（-1〜1）・幅の向き（-1〜1）・長さ ÷ 幅・種
	nointerpolation float4 Pick : TEXCOORD2;	// 分けた筆の色を拾う所（画素 2 つ。x が負なら Color をそのまま使う）
	noperspective float4 Shift : TEXCOORD1;		// 遅れでずれた分（画素）・ビュー空間の深度の逆数・幅の半分（画素）
};

/// ビュー空間の位置 → 画素
float2 stroke_to_pixel( float3 v )
{
	const float2 size = StrokeScreen;
	const float z = max( v.z, 0.01f );

	return float2( ( v.x * Projection._11 / z * 0.5f + 0.5f ) * size.x, ( 0.5f - v.y * Projection._22 / z * 0.5f ) * size.y );
}

/// 今の視点のビュー空間 → 手の視点のビュー空間
float3 stroke_to_hand_view( float3 v, int hand )
{
	const float3 world = mul( (float3x3)View, v - View[ 3 ].xyz );
	return mul( float4( world, 1.f ), StrokeHandView[ hand ] ).xyz;
}

/// 手の遅れによる画面のずれ（画素。上限で丸める）
float2 stroke_lag_shift( float3 v, int hand )
{
	const float3 h = stroke_to_hand_view( v, hand );

	if ( h.z < 0.05f )
	{
		return float2( 0.f, 0.f );
	}

	const float2 shift = ( stroke_to_pixel( h ) - stroke_to_pixel( v ) ) * StrokeLag;
	const float l = length( shift );

	return l > 0.001f ? shift * ( StrokeMaxShift * ( 1.f - exp( -l / StrokeMaxShift ) ) / l ) : shift;
}

float2 stroke_random2( float2 seed )
{
	return float2( style_hash12( seed * 431.7f + 3.1f ), style_hash12( seed * 293.3f + 17.9f ) );
}

/// 輪郭の線と走りすぎる筆の太さの倍率。拍の頭のコマほど太く描く筆が出る（太さは筆ごと・コマごとにばらつく）
float stroke_line_accent( float seed )
{
	return 1.f + stroke_beat_wild() * 1.6f * stroke_random2( float2( seed * 1.37f, stroke_drawing() * 0.173f + 0.41f ) ).x;
}

/// 周りより暗すぎる色を、周りの色へ寄せて、周りの明るさの 7 割までにする（ひび・目地の黒を拾った筆が 1 本だけ浮くのを防ぐ）
float3 stroke_limit_dark( float3 c, float3 around )
{
	const float luma = style_luma( c );
	const float around_luma = style_luma( around );
	return lerp( c, around, saturate( ( 0.7f * around_luma - luma ) / max( around_luma - luma, 0.001f ) ) );
}

GS_STROKE_INPUT vs_stroke( VS_STROKE_INPUT input )
{
	GS_STROKE_INPUT output = ( GS_STROKE_INPUT ) 0;

	const float seed = input.Params.z;
	const bool is_run = input.Params.w > 15.f;			// 面を塗る筆のうち、走りすぎるもの
	const bool is_line = input.Params.w > 5.f && ! is_run;
	const int kind = int( input.Params.w + 0.5f );
	const float2 size = StrokeScreen;

	float3 center = mul( common_mul_world( float4( input.Position, 1.f ), World ), View ).xyz;
	const float3 direction = mul( mul( normalize( input.Direction.xyz ), (float3x3)World ), (float3x3)View );
	const float3 normal = common_wv_norm( normalize( input.Normal.xyz ) );
	const float scale = length( direction );
	float3 along = direction * input.Params.x;
	float3 side = normalize( cross( normal, direction ) ) * ( input.Params.y * scale );

	if ( is_run && frac( seed * 61.7f ) >= StrokeFillOvershoot )
	{
		return output;
	}

	if ( center.z < 0.15f || ( ! is_line && dot( normal, center ) > 0.f ) )
	{
		return output;
	}

	const float2 px = stroke_to_pixel( center );
	const float pixels_per_length = Projection._22 * size.y * 0.5f / center.z;
	const float margin = length( along ) * pixels_per_length + 80.f;

	if ( px.x < -margin || px.y < -margin || px.x > size.x + margin || px.y > size.y + margin )
	{
		return output;
	}

	// 今の距離に合う太さの段だけを出す（段の境では、細くしながら減らす）
	float presence = 1.f;
	float order = 1.f;
	float split = 0.f;
	bool is_finest_split = false;
	bool is_grass = false;

	if ( is_line )
	{
		presence = saturate( length( along ) * pixels_per_length / 14.f - seed * 1.5f );
	}
	else
	{
		const float width = exp2( input.Normal.w * 127.f / 12.f ) * scale;
		const float t = log2( width * pixels_per_length / StrokeWidth ) + ( seed - 0.5f ) * 0.5f;
		const bool is_finest = ( kind & 1 ) != 0;
		is_finest_split = is_finest && ! is_run;
		const bool is_coarsest = ( kind & 2 ) != 0;

		presence = ( is_coarsest ? 1.f : smoothstep( -0.5f, 0.2f, t ) ) * ( is_finest ? 1.f : 1.f - smoothstep( 1.8f, 2.4f, t ) );
		order = saturate( ( 2.4f - t ) / 3.f ) * 0.5f + seed * 0.2f;
		split = t < 0.9f ? 0.f : ( t < 1.9f ? 2.f : 3.f );
	}

	if ( presence < 0.08f )
	{
		return output;
	}

	// 輪郭の線は、すぐ脇に自分の面が見えている所だけに引く。
	// 裏を向いた面は塗らないので、これが無いと輪郭だけが浮いて見える（カメラが頭の中にある、自分の体など）
	if ( is_line )
	{
		const float2 line_vector = stroke_to_pixel( center + along * 0.1f ) - px;
		const float2 across = float2( -line_vector.y, line_vector.x ) / max( length( line_vector ), 0.0001f );
		bool has_own_face = false;

		[unroll]
		for ( int k = 0; k < 4; ++k )
		{
			const float depth = style_normal_depth_at( px + across * ( ( k & 1 ) * 2.f - 1.f ) * ( k < 2 ? 2.f : 5.f ) ).a;

			has_own_face = has_own_face || abs( depth - center.z ) < center.z * 0.1f + 0.05f;
		}

		if ( ! has_own_face )
		{
			return output;
		}
	}

	// 見えている所の色を、筆の前後と真ん中の 3 か所から拾う。どこも隠れていれば描かない。
	// いちばん暗い所は捨てる（元の絵の黒い輪郭線を拾って、1 本だけ焦げたような色の筆になるのを防ぐ）
	float4 color = float4( 0.f, 0.f, 0.f, 0.f );
	float4 darkest = float4( 0.f, 0.f, 0.f, 0.f );
	float darkest_luma = 10.f;

	[unroll]
	for ( int n = -1; n <= 1; ++n )
	{
		const float3 p = center + along * ( n * 0.45f );
		const float2 q = stroke_to_pixel( p );

		const float depth = style_normal_depth_at( q ).a;

		// 塗りの筆は、面の外（奥の別の物）の色も拾わない。輪郭の線は物の際にあるので、奥が見えていてもよい
		if ( p.z > 0.1f && q.x >= 0.f && q.y >= 0.f && q.x < size.x && q.y < size.y
			&& depth > p.z * 0.985f - 0.04f && ( is_line || depth < p.z * 1.1f + 0.1f ) )
		{
			const float4 tap = float4( style_color_at( q ), 1.f );
			const float luma = style_luma( tap.rgb );

			color += tap;

			if ( luma < darkest_luma )
			{
				darkest = tap;
				darkest_luma = luma;
			}
		}
	}

	if ( color.a < 0.5f )
	{
		return output;
	}

	if ( color.a > 1.5f )
	{
		color -= darkest;
	}

	const float2 jitter = stroke_random2( float2( seed, input.Position.x + input.Position.z ) ) - 0.5f;
	float3 c = color.rgb / color.a;

	// 周りの色（同じ深度の所だけ）
	float4 around = float4( c, 1.f );

	[unroll]
	for ( int m = 0; m < 4; ++m )
	{
		const float3 p = center + along * ( ( m & 1 ) * 2.f - 1.f ) * 0.8f + side * ( ( m & 2 ) - 1.f ) * ( is_line ? 12.f : 4.f );	// 線は細いので、元の絵の黒い輪郭線の外まで離れて拾う
		const float2 q = stroke_to_pixel( p );
		const float depth = style_normal_depth_at( q ).a;

		if ( p.z > 0.1f && abs( depth - p.z ) < p.z * 0.1f )
		{
			around += float4( style_color_at( q ), 1.f );
		}
	}

	c = stroke_limit_dark( c, around.rgb / around.a );

	if ( is_line )
	{
		c *= 1.f - StrokeLineDarkness;
	}
	else
	{
		c = style_saturate_color( c, StrokeVividness );
		c = c * ( 1.f + jitter.x * StrokeColorJitter ) + float3( 1.f, 0.2f, -1.f ) * ( jitter.y * StrokeColorJitter * 0.25f );
	}

	// 草 : 上を向いた緑の面の筆は、根元を面に付けて立てる（一部は寝かせたまま、下地にする）
	const float greenness = ( c.g - max( c.r, c.b ) ) / max( c.g, 0.05f );
	const float3 world_normal = common_w_norm( normalize( input.Normal.xyz ) );

	if ( ! is_line && world_normal.y > 0.7f && greenness > 0.12f + frac( seed * 53.1f ) * 0.15f && frac( seed * 29.7f ) < StrokeGrass )
	{
		if ( is_run )
		{
			return output;		// 草の上では走らせない
		}

		const float2 lean = stroke_random2( float2( seed, input.Position.z ) ) - 0.5f;
		const float3 up = mul( normalize( float3( lean.x * 0.9f, 1.f, lean.y * 0.9f ) ), (float3x3)View );
		const float half_length = min( length( along ) * 0.8f, 0.22f );

		along = up * half_length;
		center += along * 0.8f;
		side = normalize( cross( center, up ) ) * min( length( side ) * 0.6f, half_length * 0.35f );
		c *= 0.8f + 0.45f * frac( seed * 11.9f );
		is_finest_split = false;
		is_grass = true;
	}

	output.Center = center;
	output.Along = along;
	output.Side = float4( side, is_run ? -2.f : ( is_grass ? -1.f : ( is_finest_split ? split : 0.f ) ) );
	output.Color = float4( saturate( c ), is_line ? 1.f : 0.f );
	output.Params = float4( seed, presence, floor( frac( seed * 37.7f ) * 3.999f ), order );

	return output;
}

static const int STROKE_SECTION_COUNT = 7;

/// 筆 1 本を帯にする（instance_id : 0 なら元の筆、1 からは分けた筆）
void stroke_emit( GS_STROKE_INPUT s, uint instance_id, inout TriangleStream< PS_STROKE_INPUT > stream )
{
	const uint split = uint( max( s.Side.w, 0.f ) + 0.5f );
	const bool is_grass = s.Side.w < -0.5f;

	if ( instance_id > split * split )
	{
		return;
	}

	// 水彩 : 大きな面は下塗りの一度の塗りで見せるので、面を塗る筆は少しだけ描き、その分大きく描く（意味なく筆が多く見えないように）
	if ( StrokeMedium > 0.5f && s.Color.a < 0.5f && ! is_grass )
	{
		if ( frac( s.Params.x * 91.7f + instance_id * 0.37f ) > StrokeWatercolorFillRatio )
		{
			return;
		}

		const float grow = clamp( 0.45f / sqrt( max( StrokeWatercolorFillRatio, 0.01f ) ), 1.f, 2.5f );

		s.Along *= grow;
		s.Side.xyz *= grow;
	}

	// 0 本目は元の筆。近くて太すぎるときは、その上に、縦横に分けた細い筆を重ねる（色はそれぞれの場所から拾い直す）
	float4 pick = float4( -1.f, -1.f, -1.f, -1.f );

	if ( instance_id > 0 )
	{
		const uint child = instance_id - 1;
		const float2 cell = ( float2( child % split, child / split ) + 0.5f ) / split * 2.f - 1.f;
		const float2 r = stroke_random2( float2( s.Params.x, child * 0.173f + 0.31f ) ) - 0.5f;
		const float3 parent_along = s.Along;
		const float3 parent_side = s.Side.xyz;

		s.Center += parent_along * ( cell.x + r.x * 0.5f / split ) + parent_side * ( cell.y + r.y * 0.5f / split );
		s.Along = ( parent_along + parent_side * ( r.x * 1.2f ) ) * ( 1.35f / split );
		s.Side.xyz = parent_side * ( ( 1.3f + r.y * 0.6f ) / split );
		s.Params.x = frac( s.Params.x * 7.3f + child * 0.381f );
		s.Params.w = 0.75f + s.Params.x * 0.35f;

		if ( s.Center.z < 0.1f )
		{
			return;
		}

		pick = float4( stroke_to_pixel( s.Center - s.Along * 0.3f ), stroke_to_pixel( s.Center + s.Along * 0.3f ) );
	}

	const float presence = s.Params.y;

	if ( presence < 0.01f )
	{
		return;
	}

	const bool is_line = s.Color.a > 0.5f;
	const float seed = s.Params.x;
	const int hand = int( s.Params.z );
	const float2 size = StrokeScreen;

	// コマごとに、両端を別々に少しずらす（描き直した線）
	// 拍に反応するのは輪郭の線だけ（面を塗る筆は落ち着かせる）
	const bool on_beat = s.Color.a > 0.5f;
	const float frame = on_beat ? stroke_drawing() : stroke_boil_frame();
	const float boil_amount = StrokeBoil * ( on_beat ? 1.f + stroke_beat_wild() * 5.f : 1.f );	// 拍の頭のコマは、大きくずらして描く
	const float2 boil_seed = float2( seed, frame * 0.137f + seed );
	const float2 boil_a = ( stroke_random2( boil_seed ) - 0.5f ) * 2.f * boil_amount;
	const float2 boil_b = ( stroke_random2( boil_seed + 5.3f ) - 0.5f ) * 2.f * boil_amount;
	const float bend = ( frac( seed * 91.3f ) - 0.5f ) * ( is_line ? 1.f : 2.2f );

	// 遅れは両端で違える（先は手について行き、根元は残る）
	const float2 shift = StrokeLag > 0.f ? stroke_lag_shift( s.Center, hand ) : float2( 0.f, 0.f );

	float3 p[ STROKE_SECTION_COUNT ];
	float2 q[ STROKE_SECTION_COUNT ];
	int n;

	[unroll]
	for ( n = 0; n < STROKE_SECTION_COUNT; ++n )
	{
		const float t = n * 2.f / ( STROKE_SECTION_COUNT - 1 ) - 1.f;

		p[ n ] = s.Center + s.Along * t + ( is_line ? float3( 0.f, 0.f, 0.f ) : s.Side.xyz * ( bend * ( t * t - 0.4f ) ) );
		p[ n ].z = max( p[ n ].z, 0.05f );
		q[ n ] = stroke_to_pixel( p[ n ] );
	}

	const float pixel_length = length( q[ STROKE_SECTION_COUNT - 1 ] - q[ 0 ] );
	const float2 screen_along = ( q[ STROKE_SECTION_COUNT - 1 ] - q[ 0 ] ) / max( pixel_length, 0.001f );
	const float2 screen_side = float2( -screen_along.y, screen_along.x );

	// 面をほぼ真横から見ているときに帯が糸のようにならないよう、幅の下限を決める
	const float2 side_pixel = stroke_to_pixel( s.Center + s.Side.xyz ) - stroke_to_pixel( s.Center );
	const float half_width = is_line ? StrokeLineSize * stroke_line_accent( seed ) * 0.5f * ( 0.6f + 0.8f * frac( seed * 17.3f ) ) : max( length( side_pixel ), 0.8f );
	const float2 side = ( is_line || dot( side_pixel, side_pixel ) < 0.64f ) ? screen_side * half_width : side_pixel;

	// 重なりの順 : 細い筆ほど、種の大きい筆ほど手前に置く（輪郭の線がいちばん手前）
	const float bias = 1.f - ( is_line ? 0.014f : 0.002f + 0.01f * s.Params.w );

	[unroll]
	for ( n = 0; n < STROKE_SECTION_COUNT; ++n )
	{
		const float t = n * 2.f / ( STROKE_SECTION_COUNT - 1 ) - 1.f;

		// 筆圧 : 置いてすぐ太く、払いで細くなる
		const float pressure = is_line
			? lerp( 0.55f, 1.f, saturate( 1.f - abs( t + 0.2f ) ) ) * ( t > 0.9f ? 0.4f : 1.f )
			: lerp( 0.7f, 1.f, saturate( ( t + 1.f ) * 3.f ) ) * lerp( 1.f, is_grass ? 0.15f : 0.55f, is_grass ? saturate( t * 0.5f + 0.5f ) : saturate( t ) * saturate( t ) );

		float2 moved = shift * ( 1.f - 0.3f * t ) + lerp( boil_a, boil_b, t * 0.5f + 0.5f );

		if ( is_line )
		{
			moved += screen_side * ( bend * ( t * t - 0.4f ) * min( pixel_length * 0.03f, 5.f ) );
		}

		const float depth = p[ n ].z * bias;

		[unroll]
		for ( int e = -1; e <= 1; e += 2 )
		{
			const float2 pixel = q[ n ] + moved + side * ( e * pressure * presence * ( is_line || is_grass ? 1.f : 1.f + StrokeMedium * ( 0.5f + 0.4f * StrokeWatercolorBleed ) ) );
			const float2 ndc = float2( pixel.x / size.x * 2.f - 1.f, 1.f - pixel.y / size.y * 2.f );

			PS_STROKE_INPUT output;

			output.Position = float4( ndc, ( Projection._33 * depth + Projection._43 ) / depth, 1.f );
			output.Color = float4( s.Color.rgb, is_grass ? 0.5f : s.Color.a );	// a : 輪郭の線なら 1、草なら 0.5（水彩で、草だけ濃くくっきり描く）
			output.Uv = float4( t, e, length( s.Along ) / max( length( s.Side.xyz ), 0.0001f ), seed );
			output.Pick = pick;
			output.Shift = float4( moved, 1.f / p[ n ].z, half_width );

			stream.Append( output );
		}
	}
}

[maxvertexcount( 14 )]
void gs_stroke( point GS_STROKE_INPUT input[ 1 ], inout TriangleStream< PS_STROKE_INPUT > stream )
{
	stroke_emit( input[ 0 ], 0, stream );
}

/// 近くて太すぎる筆を、その場で細い筆に分ける版（分けない筆でも 10 回呼ばれるので、近くの区画だけに使う）
[instance( 10 )]
[maxvertexcount( 14 )]
void gs_stroke_split( point GS_STROKE_INPUT input[ 1 ], inout TriangleStream< PS_STROKE_INPUT > stream, uint instance_id : SV_GSInstanceID )
{
	stroke_emit( input[ 0 ], instance_id, stream );
}

static const int STROKE_RUN_BODY_COUNT = 5;		// 走りすぎる線 : 終点までの節の数
static const int STROKE_RUN_ARC_COUNT = 15;		// 走りすぎた弧の節の数

/**
 * 輪郭の線と、面を塗る筆のうち走りすぎるもの。輪郭の線は一部だけが、終点を通り過ぎて弧を描き、戻ろうとする（2012 年の blue-sky-canvas-3d の筆。human_touch と同じ考え方）
 *
 * 当時は、向きを少しずつ直しながら終点へ歩き、終点をうまく通れないと走り続けた。歩くほど太くなるのも当時のまま。
 * ここでは 1 歩ずつ歩かず、向きをずらして出た線と、だんだん小さくなる弧で、その跡を作る
 */
[maxvertexcount( 40 )]
void gs_stroke_line( point GS_STROKE_INPUT input[ 1 ], inout TriangleStream< PS_STROKE_INPUT > stream )
{
	const GS_STROKE_INPUT s = input[ 0 ];
	const float seed = s.Params.x;
	const float presence = s.Params.y;

	float3 from = s.Center - s.Along;
	float3 to = s.Center + s.Along;
	from.z = max( from.z, 0.05f );
	to.z = max( to.z, 0.05f );

	const float2 a = stroke_to_pixel( from );
	const float2 b = stroke_to_pixel( to );
	const float l = length( b - a );

	const bool is_run = s.Side.w < -1.5f;

	if ( is_run && ( presence < 0.01f || l < StrokeOvershootSize * 0.8f ) )
	{
		return;
	}

	// 短い線は走りすぎない（小さな物が弧だらけになる）
	if ( ! is_run && ( presence < 0.01f || frac( seed * 61.7f ) >= StrokeOvershoot || l < StrokeOvershootSize * 1.5f ) )
	{
		stroke_emit( s, 0, stream );
		return;
	}

	const float frame = stroke_drawing();
	const float wild = saturate( stroke_beat_wild() );
	const float2 boil = ( stroke_random2( float2( seed, frame * 0.137f + seed ) ) - 0.5f ) * 2.f * StrokeBoil * ( 1.f + wild * 5.f );
	const float curl = stroke_curl_seed( seed );	// 形はコマごとに選び直す。どの筆が丸まるか・色の種類は seed のまま
	const float2 shift = ( StrokeLag > 0.f ? stroke_lag_shift( s.Center, int( s.Params.z ) ) : float2( 0.f, 0.f ) ) + boil;

	const float2 along = ( b - a ) / l;
	const float2 side = float2( -along.y, along.x );
	const float turn_sign = frac( curl * 23.9f ) < 0.5f ? -1.f : 1.f;
	// 弧 : 1 節の長さは同じで、曲がる角度が先へ行くほど増える（勢いで通り過ぎてから、急に曲がって戻る）
	const float total_turn = lerp( 0.7f, lerp( 3.2f, 5.6f, wild ), frac( curl * 143.1f ) );		// 拍の頭のコマほど、深く巻く形が出る					// 弧で曲がる角度（ラジアン）
	const bool is_paint = is_run || frac( seed * 301.7f ) < 0.65f;									// 黒い線ではなく、面の色の太い筆で縁をなぞる
	const float radius = ( is_paint ? 1.5f : 1.f ) * min( StrokeOvershootSize * lerp( 0.5f, lerp( 1.6f, 2.6f, wild ), frac( curl * 77.3f ) * frac( curl * 77.3f ) ), l * ( 0.4f + 0.2f * wild ) );
	const float start_angle = -lerp( 0.08f, 0.3f, frac( curl * 39.1f ) ) * turn_sign;										// 終点を、外へそれながら通り過ぎる
	const float run_width = clamp( length( stroke_to_pixel( s.Center + s.Side.xyz ) - stroke_to_pixel( s.Center ) ), StrokeWidth * 0.35f, StrokeWidth * 0.8f );
	const float half_width = ( is_run ? run_width : is_paint ? StrokeWidth * lerp( 0.35f, 0.6f, frac( seed * 211.3f ) ) * stroke_line_accent( seed ) : StrokeLineSize * stroke_line_accent( seed ) * 0.5f ) * presence;
	const float4 color = is_run ? s.Color : is_paint ? float4( saturate( s.Color.rgb / max( 1.f - StrokeLineDarkness, 0.05f ) ), 0.f ) : s.Color;	// 頂点シェーダーが線として暗くした分を戻す

	float2 position = a;
	float angle = start_angle;

	[unroll]
	for ( int n = 0; n < STROKE_RUN_BODY_COUNT + STROKE_RUN_ARC_COUNT; ++n )
	{
		float2 direction;
		float depth;

		if ( n < STROKE_RUN_BODY_COUNT )
		{
			// 終点まで : 外へふくらんでから終点へ向かう（終点での向きが start_angle になる曲線）
			const float t = n / float( STROKE_RUN_BODY_COUNT );
			const float h = tan( start_angle ) * l;

			position = lerp( a, b, t ) + side * ( h * t * t * ( t - 1.f ) );
			direction = normalize( along + side * ( h * ( 3.f * t * t - 2.f * t ) / l ) );
			depth = lerp( from.z, to.z, t );
		}
		else
		{
			// 終点から先 : 向きを直す力が強くなっていき、弧がだんだん小さくなる
			const float u = ( n - STROKE_RUN_BODY_COUNT ) / float( STROKE_RUN_ARC_COUNT - 1 );
			const float step_turn = total_turn * ( 0.15f + 1.7f * u ) / ( STROKE_RUN_ARC_COUNT - 1 );
			const float step_length = radius * max( total_turn, 1.8f ) / ( STROKE_RUN_ARC_COUNT - 1 );

			if ( n == STROKE_RUN_BODY_COUNT )
			{
				position = b;
			}
			else
			{
				const float middle = angle + turn_sign * step_turn * 0.5f;
				position += ( along * cos( middle ) + side * sin( middle ) ) * step_length;
				angle += turn_sign * step_turn;
			}

			direction = along * cos( angle ) + side * sin( angle );
			depth = to.z;
		}

		const float walked = n / float( STROKE_RUN_BODY_COUNT + STROKE_RUN_ARC_COUNT - 1 );
		const float width = half_width * lerp( 0.6f, is_paint ? 1.7f : 2.6f, walked ) * ( n == STROKE_RUN_BODY_COUNT + STROKE_RUN_ARC_COUNT - 1 ? 0.5f : 1.f );
		const float2 normal = float2( -direction.y, direction.x );
		const float biased = depth * ( 1.f - 0.014f );

		[unroll]
		for ( int e = -1; e <= 1; e += 2 )
		{
			const float2 pixel = position + shift + normal * ( e * width );

			PS_STROKE_INPUT output;

			output.Position = float4( pixel.x / StrokeScreen.x * 2.f - 1.f, 1.f - pixel.y / StrokeScreen.y * 2.f, ( Projection._33 * biased + Projection._43 ) / biased, 1.f );
			output.Color = color;
			output.Uv = float4( walked * 2.f - 1.f, e, l / max( half_width, 1.f ), seed );
			output.Pick = float4( -1.f, -1.f, -1.f, -1.f );
			output.Shift = float4( shift, 1.f / depth, width );

			stream.Append( output );
		}
	}
}

/// 水彩の紙の色
static const float3 STROKE_PAPER_COLOR = float3( 0.97f, 0.95f, 0.9f );

/// 水彩 : 絵の具の色。掛け合わせて重ねるので、少し明るく鮮やかにしておく（重ねると濃くなる）
float3 stroke_watercolor_pigment( float3 c )
{
	return saturate( style_saturate_color( c, 1.15f ) * 1.08f );
}

/**
 * 水彩 : 筆 1 本の濃さの形
 *
 * にじみ : 端は大きなむらでゆらぎながら、ぼけて消える。縁 : 乾くときに絵の具が端へ寄るので、縁が少し濃い。
 * 粒 : 紙の目に絵の具がたまり、ざらつく。筆の中の毛の筋は弱く残す
 */
float stroke_watercolor_alpha( float2 px, float t, float v, float seed, float bristle )
{
	const float flow = style_value_noise( px * 0.045f + seed * 7.3f ) * 0.65f + style_value_noise( px * 0.15f + seed * 3.1f ) * 0.35f;
	const float bleed = StrokeWatercolorBleed;
	const float across = abs( v ) + ( flow - 0.5f ) * 0.7f * bleed;
	const float along = abs( t ) + ( flow - 0.5f ) * 0.5f * bleed;
	const float soft = lerp( 0.08f, 0.45f, bleed );

	// 中はにじんで薄く、乾いた縁は細く濃い（縁の手前で絵の具がたまる）
	const float edge = max( across, along * 0.95f );
	const float body = ( 1.f - smoothstep( 0.9f - soft * 0.35f, 0.97f, across ) ) * ( 1.f - smoothstep( 0.9f - soft * 0.3f, 0.99f, along ) );
	const float inside = lerp( 1.f, 0.88f + 0.12f * ( 1.f - smoothstep( 0.f, 0.8f, edge ) ), bleed );
	const float rim = smoothstep( 0.7f, 0.9f, edge ) * body;
	const float grain = style_value_noise( px * 0.55f ) * 0.6f + style_value_noise( px * 1.3f + 17.f ) * 0.4f;

	return body * ( inside * 0.92f + 0.12f * rim ) * ( 0.93f + 0.14f * grain ) * ( 0.96f + 0.04f * bristle );	// 濃さのむらは小さく（同じ色の面が、塗りむらに見えないように）
}

float4 ps_stroke( PS_STROKE_INPUT input ) : SV_Target
{
	const float2 px = input.Position.xy;
	const float depth = 1.f / input.Shift.z;

	// 手前の物の上には、はみ出さない（奥へは、はみ出してよい）
	clip( style_normal_depth_at( px - input.Shift.xy ).a - ( depth * 0.97f - 0.08f ) );

	const float seed = input.Uv.w;
	const float t = input.Uv.x;
	const float v = input.Uv.y;
	float3 c = input.Color.rgb;
	float alpha;

	if ( input.Pick.x >= 0.f )
	{
		// 分けた筆 : 2 か所のうち明るい方の色（黒い輪郭線を避ける）。見えていない所なら元の筆の色のまま
		const float3 a = style_color_at( input.Pick.xy );
		const float3 b = style_color_at( input.Pick.zw );
		const float2 jitter = stroke_random2( float2( seed, 0.77f ) ) - 0.5f;

		if ( style_normal_depth_at( input.Pick.xy ).a > depth * 0.8f && style_normal_depth_at( input.Pick.xy ).a < depth * 1.25f )
		{
			c = stroke_limit_dark( style_luma( a ) > style_luma( b ) ? a : b, c );
			c = style_saturate_color( c, StrokeVividness );
			c = saturate( c * ( 1.f + jitter.x * StrokeColorJitter ) + float3( 1.f, 0.2f, -1.f ) * ( jitter.y * StrokeColorJitter * 0.25f ) );
		}
	}

	if ( input.Color.a > 0.5f )
	{
		// 輪郭の線 : 鉛筆のかすれ
		const float grain = style_value_noise( px * 0.7f + seed * 91.f );
		alpha = saturate( ( 1.f - abs( v ) ) * 2.5f ) * lerp( 1.f, 0.35f + grain, StrokeDry );
	}
	else
	{
		// 毛の筋 : 幅の向きに細かく、長さの向きに長いむら
		const float bristle_count = clamp( input.Shift.w * 0.7f, 2.f, 12.f );
		const float bristle = style_value_noise( float2( t * input.Uv.z * 0.3f + seed * 57.f, v * bristle_count + seed * 131.f ) );
		const float rag = style_value_noise( float2( v * bristle_count * 0.7f + seed * 71.f, seed * 13.f ) );

		// 置いた所は丸く、払った所は毛がばらける
		const float edge = ( 1.f - smoothstep( 0.72f, 1.f, abs( v ) + ( bristle - 0.5f ) * 0.35f * StrokeDry ) ) * ( 1.f - smoothstep( 0.9f, 1.f, abs( v ) ) );
		const float start = smoothstep( 0.f, 0.12f, t + 1.f - 0.12f * v * v - rag * 0.08f );
		const float finish = 1.f - smoothstep( 0.f, 0.15f, t - 1.f + 0.15f + rag * 0.55f * StrokeDry );
		const float dry = 1.f - StrokeDry * smoothstep( 0.1f, 1.f, t ) * smoothstep( 0.45f, 0.75f, bristle );

		alpha = edge * start * finish * dry;
		c *= 0.92f + 0.16f * bristle;

		[branch]
		if ( StrokeMedium > 0.5f && abs( input.Color.a - 0.5f ) > 0.1f )
		{
			alpha = stroke_watercolor_alpha( px, t, v, seed, bristle );	// 草は、立っているのが分かるよう、不透明のときの形のまま
		}
	}

	[branch]
	if ( StrokeMedium > 0.5f )
	{
		// 水彩 : 紙の上の色として出し、下と暗い方を残す（StrokeWatercolorBlend）。筆の薄い所からは、下の色と紙が透ける
		clip( alpha - 0.01f );
		// a : 濡れ具合（にじみの計算で、濡れている所ほど色が流れる）。筆ごとに、濡れた上に置いたか乾いた上に置いたかを変える
		const bool is_grass = abs( input.Color.a - 0.5f ) < 0.1f;
		// 3 割ほどが濡れた筆（残りは乾いた筆で、形と縁がくっきり残る）。輪郭の線と草は濡らさない
		const float wet = input.Color.a > 0.4f || frac( seed * 47.3f ) > 0.3f ? 0.f : alpha * lerp( 0.6f, 1.f, frac( seed * 13.9f ) );
		const float opacity = input.Color.a > 0.5f ? 0.85f : is_grass ? 0.8f : StrokeWatercolorOpacity;	// 草は濃く（立っているのが分かるように）

		return float4( lerp( STROKE_PAPER_COLOR, stroke_watercolor_pigment( is_grass ? c * 0.8f : c ) * STROKE_PAPER_COLOR, saturate( alpha * opacity ) ), wet );
	}

	clip( alpha - 0.1f );
	return float4( c, alpha );
}

/// 筆の端を、MSAA の点の数で半透明にする（重なりの順を気にせずに描ける）
BlendState StrokeBlend
{
	AlphaToCoverageEnable = True;
	BlendEnable[ 0 ] = False;
};

/// 水彩 : 下の色に掛け合わせる（結果 = 下の色 × 筆の出す色）。掛け算なので、重なりの順によらない
BlendState StrokeWatercolorBlend
{
	AlphaToCoverageEnable = False;
	BlendEnable[ 0 ] = True;
	SrcBlend = ONE;
	DestBlend = ONE;
	BlendOp = MIN;			// 暗い方を残す。同じ色の筆は何本重ねても 1 本の濃さで止まり、塗りむらにならない（違う色は暗い方が見える）
	SrcBlendAlpha = ONE;
	DestBlendAlpha = ONE;
	BlendOpAlpha = MAX;		// a は濡れ具合。いちばん濡れた筆の値を残す
};

technique11 stroke
{
	pass main
	{
		SetBlendState( StrokeBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_5_0, vs_stroke() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( CompileShader( gs_5_0, gs_stroke() ) );
		SetPixelShader( CompileShader( ps_5_0, ps_stroke() ) );

		RASTERIZERSTATE = Debug;
	}
}

/// 水彩の版 : 下の色に掛け合わせる。重なりの順によらないので深度は使わない（手前の物との前後は、法線と深度のテクスチャで切る）
technique11 stroke_watercolor
{
	pass main
	{
		SetBlendState( StrokeWatercolorBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( NoDepthTest, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_5_0, vs_stroke() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( CompileShader( gs_5_0, gs_stroke() ) );
		SetPixelShader( CompileShader( ps_5_0, ps_stroke() ) );

		RASTERIZERSTATE = Debug;
	}
}

technique11 stroke_split
{
	pass main
	{
		SetBlendState( StrokeBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_5_0, vs_stroke() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( CompileShader( gs_5_0, gs_stroke_split() ) );
		SetPixelShader( CompileShader( ps_5_0, ps_stroke() ) );

		RASTERIZERSTATE = Debug;
	}
}

/// 水彩の版 : 下の色に掛け合わせる。重なりの順によらないので深度は使わない（手前の物との前後は、法線と深度のテクスチャで切る）
technique11 stroke_split_watercolor
{
	pass main
	{
		SetBlendState( StrokeWatercolorBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( NoDepthTest, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_5_0, vs_stroke() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( CompileShader( gs_5_0, gs_stroke_split() ) );
		SetPixelShader( CompileShader( ps_5_0, ps_stroke() ) );

		RASTERIZERSTATE = Debug;
	}
}

technique11 stroke_line
{
	pass main
	{
		SetBlendState( StrokeBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( WriteDepth, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_5_0, vs_stroke() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( CompileShader( gs_5_0, gs_stroke_line() ) );
		SetPixelShader( CompileShader( ps_5_0, ps_stroke() ) );

		RASTERIZERSTATE = Debug;
	}
}

/// 水彩の版 : 下の色に掛け合わせる。重なりの順によらないので深度は使わない（手前の物との前後は、法線と深度のテクスチャで切る）
technique11 stroke_line_watercolor
{
	pass main
	{
		SetBlendState( StrokeWatercolorBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( NoDepthTest, 0xFFFFFFFF );

		SetVertexShader( CompileShader( vs_5_0, vs_stroke() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( CompileShader( gs_5_0, gs_stroke_line() ) );
		SetPixelShader( CompileShader( ps_5_0, ps_stroke() ) );

		RASTERIZERSTATE = Debug;
	}
}

// ---------------------------------------------------------------- 下塗り

/// 先に描いておいた筆の跡（blue_sky::graphics::stroke::BrushTile。大きさは C++ 側と同じにする）
Texture2D stroke_tile : register( t2 );

static const float2 STROKE_TILE_CELL = float2( 100.f, 16.f );		// ます目の大きさ（画素）
static const float2 STROKE_TILE_COUNT = float2( 10.f, 16.f );		// ます目の数
static const float STROKE_TILE_VARIANT_COUNT = 4.f;

/**
 * 面にくっついた筆を 1 層重ねる。style_stroke_layer と同じ絵になるように、先に描いておいた筆の跡を 1 回読むだけで済ませる
 * @param width 筆の幅（ワールドの長さ） @param presence 筆を置く割合（0〜1）
 */
float3 stroke_tile_layer( float3 under, StyleSurface s, float2 px, float variant, float width, float presence, float color_jitter )
{
	const float angle = 0.35f + ( s.Seed - 0.5f ) * 1.6f;
	const float2 d = float2( cos( angle ), sin( angle ) );
	const float2 uv = float2( dot( s.Uv, d ), dot( s.Uv, float2( -d.y, d.x ) ) );
	const float2 cell_size = float2( width * 5.f, width * 0.8f );
	const float layer_seed = log2( width ) * 7.3f + s.Seed * 61.f;

	const float2 cell = uv / cell_size;
	const float2 slide = floor( float2( style_hash12( layer_seed.xx ), style_hash12( layer_seed.xx + 7.7f ) ) * STROKE_TILE_COUNT );		// 層と面ごとに、違う所を読む
	const float2 texel = min( frac( ( cell + slide ) / STROKE_TILE_COUNT ) * STROKE_TILE_COUNT * STROKE_TILE_CELL, STROKE_TILE_COUNT * STROKE_TILE_CELL - 1.f );
	const float4 brush = stroke_tile.Load( int3( texel.x, texel.y + variant * STROKE_TILE_COUNT.y * STROKE_TILE_CELL.y, 0 ) );

	if ( brush.r < 0.001f )
	{
		return under;
	}

	const float index = round( brush.r * 255.f ) - 1.f;
	const float row = floor( index / 3.f );
	const float2 id = floor( cell ) + float2( index - row * 3.f - 1.f, row - 2.f );
	const float2 key = id + layer_seed;

	if ( presence < 1.f && style_hash12( key + 87.9f ) > presence )
	{
		return under;
	}

	// 筆 1 本の色 : 筆の中心の、元の絵の色（中心が面の外なら、今の画素の色）
	const float2 o = ( id + 0.5f + brush.ba * 2.f - 1.f ) * cell_size - uv;
	float2 p = style_surface_to_screen( s, float2( o.x * d.x - o.y * d.y, o.x * d.y + o.y * d.x ) );

	if ( ! style_is_same_surface( s, p ) )
	{
		p = px;
	}

	float3 c = ( style_color_at( p ) + style_color_at( p + float2( 2.f, 1.f ) ) + style_color_at( p - float2( 2.f, 1.f ) ) ) / 3.f;

	// 1 本ごとに、絵の具の混ぜ方が少し違う
	const float3 jitter = float3( style_hash12( key + 3.3f ), style_hash12( key + 6.6f ), style_hash12( key + 9.9f ) ) - 0.5f;
	c *= 1.f + ( jitter.x + jitter * 0.5f ) * color_jitter;

	return lerp( under, saturate( c ), brush.g );
}

Texture2D stroke_foreground : register( t5 );	// 水彩 : 背景でない物（アイテム・敵など）の法線と深度（描いていない所は 0）

/// 水彩 : 背景でない物（アイテム・敵など）の所か（にじませず、くっきり描く）
bool stroke_is_foreground( float2 px )
{
	const int2 c = clamp( int2( px ), int2( 0, 0 ), style_size() - 1 );
	return stroke_foreground.Load( int3( c, 0 ) ).a != 0.f;
}

/**
 * 水彩 : 空の色。周りの円（半径 20 画素）の 12 点を回しながら散らして読み、空の所だけで平均する（升目の塊が出ないように、なめらかに）
 */
float3 stroke_sky_color( float2 px )
{
	const float turn = style_hash12( px ) * 6.2832f;
	float3 sum = style_color_at( px );
	float weight = 1.f;

	[unroll]
	for ( int n = 0; n < 12; ++n )
	{
		const float angle = n * 2.39996f + turn;
		const float2 q = px + float2( cos( angle ), sin( angle ) ) * 20.f * sqrt( ( n + 0.5f ) / 12.f );
		const float w = style_normal_depth_at( q ).a >= STYLE_FAR ? 1.f : 0.f;

		sum += style_color_at( q ) * w;
		weight += w;
	}

	return sum / weight;
}

/**
 * 下塗り用の、軽い「筆で塗る」（style_paint と同じ作り）
 *
 * 空と地面と、骨で動く物（筆のデータが無い）はこれがそのまま絵になるので 3 層重ねる。物体の所は上の筆でほとんど隠れるので 1 層だけにする
 */
float3 stroke_under_paint( float2 px, float2 seed )
{
	const float2 q = px + style_wobble( px, seed, 160.f, 3.f * StyleBoilAmount );
	const StyleSurface s = style_surface_at( q );
	const bool is_skin = style_normal_depth.Load( int3( clamp( int2( q ), int2( 0, 0 ), style_size() - 1 ), 0 ) ).a < 0.f;		// 骨で動く物（筆のデータが無い）
	const float variant = StyleBoilAmount > 0.f ? floor( frac( seed.x ) * STROKE_TILE_VARIANT_COUNT ) : 0.f;

	const float lod = log2( max( StyleStrokeSize, 2.f ) * s.PixelSize );
	const float level = floor( lod );
	const float fine = exp2( level );

	float3 c = style_region_color( q, StyleRegionRadius, 0.f, 8 ) * 0.8f;
	c = stroke_tile_layer( c, s, q, variant, fine * 4.f, 1.f, 0.16f );

	[branch]
	if ( s.NormalDepth.a >= STYLE_FAR || is_skin )
	{
		c = stroke_tile_layer( c, s, q, variant, fine * 2.f, 0.95f, 0.2f );
		c = stroke_tile_layer( c, s, q, variant, fine, 0.9f * ( 1.f - ( lod - level ) ), 0.2f );
	}

	c = style_saturate_color( c, StyleSaturation );
	c *= lerp( 0.8f, 1.05f, saturate( style_light( s.NormalDepth ) - StyleToneBias ) );

	[branch]
	if ( is_skin )
	{
		c = lerp( c, c * 0.25f, style_geometry_edge( q, StyleLineWidth ) * StyleLineStrength );
	}

	c *= 1.f + ( style_value_noise( px * 0.9f ) - 0.5f ) * 0.08f * StylePaperGrain;

	return saturate( c );
}

/**
 * 筆の下の塗り : 画面の筆（stroke_under_paint）で塗り、物体の所は少し暗くする（筆の隙間が陰のように見える）。空と地面はこれがそのまま絵になる
 *
 * 下塗りも 1 本目の手の分だけ遅らせる（輪郭と塗りがずれて、版ずれのように見える）
 */
float4 ps_stroke_under( COMMON_POS_UV input ) : SV_Target
{
	const float2 px = input.Position.xy;
	const float2 seed = style_boil_seed();
	const StyleSurface s = style_surface_at( px );
	const float2 q = StrokeLag > 0.f ? px - stroke_lag_shift( s.ViewPosition, 0 ) : px;

	const float3 c = stroke_under_paint( q, seed );

	const bool is_far = style_normal_depth_at( q ).a >= STYLE_FAR;

	[branch]
	if ( StrokeMedium > 0.5f && stroke_is_foreground( px ) )
	{
		// 水彩 : 背景でない物（アイテム・敵など）は不透明の下塗りのまま。にじませず、上に不透明の筆で描く
		return float4( c, 0.f );
	}

	[branch]
	if ( StrokeMedium > 0.5f && is_far )
	{
		// 水彩 : 空は筆を置かず、広く色をならして一度で塗る（空の箱の面の境目で色が変わっても、筆の縁が輪郭のように出ない）。
		// いつも濡らしておき、にじみで色を溶かし合わせる
		const float3 sky = style_saturate_color( stroke_sky_color( q ), StyleSaturation );
		const float bloom = style_value_noise( q * 0.003f + seed * 0.2f );
		const float wash = saturate( StrokeWatercolorWash * 0.85f * ( 0.94f + 0.12f * bloom ) );

		return float4( lerp( STROKE_PAPER_COLOR, stroke_watercolor_pigment( sky ) * STROKE_PAPER_COLOR, wash ), 0.9f );
	}

	[branch]
	if ( StrokeMedium > 0.5f )
	{
		// 水彩 : 紙に薄く色を敷いた下塗り。濃さは場所ごとにむらを付け、紙の目でざらつかせる（空は少し濃く、物体の上は筆で重ねるので薄く）
		const float bloom = style_value_noise( q * 0.005f + seed * 0.3f ) * 0.7f + style_value_noise( q * 0.02f ) * 0.3f;
		const float grain = style_value_noise( q * 0.7f );
		const float wash = saturate( StrokeWatercolorWash * ( is_far ? 0.85f : 0.9f ) * ( 0.93f + 0.14f * bloom ) * ( 0.96f + 0.08f * grain ) );	// むらは小さく

		// a : 濡れ具合。大きなむらで、濡れた所と乾いた所を分ける（濡れた所どうしで、色がにじんで混ざる）
		const float wet = smoothstep( 0.55f, 0.8f, style_value_noise( q * 0.004f + seed * 0.2f + 31.f ) ) * 0.7f;	// 濡れた所はまばら

		return float4( lerp( STROKE_PAPER_COLOR, max( stroke_watercolor_pigment( c ), 0.22f ) * STROKE_PAPER_COLOR, wash ), wet );	// 暗い色も黒までは沈めない
	}

	return float4( c * ( is_far ? 1.f : 0.85f ), 1.f );
}

technique11 post_effect_stroke_under
{
	pass main
	{
		SetBlendState( NoBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );	// 前に描いた筆の重ね方（掛け合わせ）を引き継がない
		SetDepthStencilState( NoDepthTest, 0xFFFFFFFF );
		SetVertexShader( CompileShader( vs_4_0, vs_post_effect() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_stroke_under() ) );

		RASTERIZERSTATE = Default;
	}
}

// ---------------------------------------------------------------- 水彩 : にじみの計算と仕上げ

Texture2D stroke_reference : register( t3 );	// 元の絵（水彩の仕上げで、細かい書き込みに使う）

/// 濡れた絵の具の層（色・a は濡れ具合）
float4 stroke_wash_at( float2 px )
{
	const int2 c = clamp( int2( px ), int2( 0, 0 ), style_size() - 1 );
	return source_texture.Load( int3( c, 0 ) );
}

float3 stroke_reference_at( float2 px )
{
	const int2 c = clamp( int2( px ), int2( 0, 0 ), style_size() - 1 );
	return stroke_reference.Load( int3( c, 0 ) ).rgb;
}

Texture2D stroke_fresh : register( t4 );	// 水彩 : このフレームに置く絵の具（下塗りと面を塗る筆。a は濡れ具合）

SamplerState stroke_linear_sampler
{
	Filter = MIN_MAG_MIP_LINEAR;
	AddressU = Clamp;
	AddressV = Clamp;
	AddressW = Clamp;
};

float4 stroke_fresh_at( float2 px )
{
	const int2 c = clamp( int2( px ), int2( 0, 0 ), style_size() - 1 );
	return stroke_fresh.Load( int3( c, 0 ) );
}

/// 紙の上の絵の具（前の回の結果）を、画素の間も補って読む
float4 stroke_flow_at( float2 px )
{
	return source_texture.SampleLevel( stroke_linear_sampler, px / float2( style_size() ), 0 );
}

/// 水彩 : にじみやすさ（0.25〜1.75 倍）。画面の場所ごとの大きなむらで、ゆっくり動く
float stroke_bleed_ease( float2 px )
{
	return lerp( 0.25f, 1.75f, smoothstep( 0.2f, 0.8f, style_value_noise( px * 0.0025f + float2( Time * 0.02f, 53.f ) ) ) );
}

/// 今の画面の点が、前のフレームの画面ではどこにあったか（画面の外・カメラの後ろなら false）
bool stroke_previous_px( float2 px, float depth, out float2 previous )
{
	const float2 ndc = float2( px.x / StrokeScreen.x * 2.f - 1.f, 1.f - px.y / StrokeScreen.y * 2.f );
	const bool is_sky = depth >= STYLE_FAR;
	const float z = is_sky ? 1.f : depth;
	const float3 view_position = float3( ndc.x * z / Projection._11, ndc.y * z / Projection._22, z );
	const float3 p = mul( float4( view_position, is_sky ? 0.f : 1.f ), StrokeReproject ).xyz;	// 空は向きだけ回す（どこまでも遠い）
	const float4 clip = mul( float4( p, 1.f ), Projection );

	previous = float2( ( clip.x / clip.w + 1.f ) * 0.5f * StrokeScreen.x, ( 1.f - clip.y / clip.w ) * 0.5f * StrokeScreen.y );

	return clip.w > 0.01f && all( previous >= 0.f ) && all( previous < StrokeScreen );
}

/**
 * 水彩 : にじみ。紙の上の絵の具を、前の回から引き継いで少しずつ流す（1 フレームに 2 回）
 *
 * 1. 前のフレームの絵の具を、深度と視点の行列で今の画面の位置へ引き寄せる（視点が動いても、絵の具は物にくっついたまま）
 * 2. 流す : ゆっくり変わる渦と、濡れた所から乾いた所へ広がる流れで、色を運ぶ（流れを遡った所の色を持ってくる）
 * 3. 混ぜる : 濡れた隣どうしで色をならす。違う色どうしが、境で少しずつ混ざっていく。物の輪郭（深度の違う所）はまたがない
 * 4. 濡れが紙に染みて広がり、広がった先（周りが乾いている所）に絵の具がたまって濃くなる。時間とともに乾いて止まる
 * 5. 乾いた所は、このフレームに置く絵の具へ寄せる（にじまない所は、今の絵のまま）
 * にじみやすさ（stroke_bleed_ease）は場所ごとに違い、ゆっくり動く。流れ・混ざり・濡れの広がりを速め、乾くのを遅くする。
 * 濡れた絵の具は、場所ごとに時刻をずらして周期ごとに置き足す（いつも画面のどこかで、にじみが始まっている）。拍が来たら、いくつかの場所で一斉に置き足す
 */
float4 ps_stroke_watercolor_flow( COMMON_POS_UV input ) : SV_Target
{
	const float2 px = input.Position.xy;
	const float4 fresh = stroke_fresh_at( px );

	[branch]
	if ( StrokeRepaint > 1.5f )
	{
		return fresh;
	}

	[branch]
	if ( stroke_is_foreground( px ) )
	{
		return float4( fresh.rgb, 0.f );	// 背景でない物（アイテム・敵など）は、にじませない
	}

	const float depth = style_normal_depth_at( px ).a;
	float2 from;

	[branch]
	if ( ! stroke_previous_px( px, depth, from ) )
	{
		return fresh;	// 画面の外から入ってきた所は、このフレームに置く絵の具のまま
	}

	// 流れの場 : ゆっくり変わる渦（雑音の勾配を 90 度回す）＋濡れた所から乾いた所へ広がる流れ
	const float time = Time * 0.12f;
	const float2 np = from * 0.006f;
	const float n0 = style_value_noise( np + time );
	const float nx = style_value_noise( np + float2( 0.05f, 0.f ) + time );
	const float ny = style_value_noise( np + float2( 0.f, 0.05f ) + time );
	const float2 curl = float2( ny - n0, n0 - nx ) / 0.05f;

	const float4 here = stroke_flow_at( from );
	const float2 grad = float2(
		stroke_flow_at( from + float2( 3.f, 0.f ) ).a - stroke_flow_at( from - float2( 3.f, 0.f ) ).a,
		stroke_flow_at( from + float2( 0.f, 3.f ) ).a - stroke_flow_at( from - float2( 0.f, 3.f ) ).a ) / 6.f;
	const float ease = stroke_bleed_ease( px );
	const float2 velocity = ( curl * 0.5f - grad * 40.f ) * StrokeFlowSpeed * here.a * ease;

	const float2 at = from - velocity;
	const float4 s = stroke_flow_at( at );

	// 混ぜる（濡れた隣どうし）
	static const float2 AROUND[ 4 ] = { float2( 1.5f, 0.f ), float2( -1.5f, 0.f ), float2( 0.f, 1.5f ), float2( 0.f, -1.5f ) };
	float3 sum = s.rgb;
	float weight = 1.f;
	float around_wet = 0.f;

	[unroll]
	for ( int n = 0; n < 4; ++n )
	{
		const float4 o = stroke_flow_at( at + AROUND[ n ] );
		const float od = style_normal_depth_at( px + AROUND[ n ] * 2.f ).a;
		const float same = abs( od - depth ) < depth * 0.08f + 0.05f ? 1.f : 0.1f;
		const float w = o.a * s.a * same * saturate( StrokeWatercolorFlow * ease );

		sum += o.rgb * w;
		weight += w;
		around_wet += o.a * same;
	}

	float3 rgb = sum / weight;
	around_wet /= 4.f;

	// 濡れが紙に染みて広がる（紙の目で、広がる先をぎざぎざに）。広がった先には絵の具がたまる
	const float paper = style_value_noise( px * 0.12f ) * 0.7f + style_value_noise( px * 0.5f ) * 0.3f;
	float wet = max( s.a, around_wet * lerp( 0.8f, 1.f, paper ) * lerp( 0.97f, 1.015f, saturate( ease - 0.5f ) ) );	// にじみやすい所ほど遠くまで広がる
	const float front = saturate( s.a - around_wet ) * step( 0.05f, s.a );

	rgb *= 1.f - StrokeWatercolorPool * front * 0.04f;

	// 乾く（1 フレームに 2 回流すので、1 回の分は半分の時間）
	wet *= exp( -StrokeDeltaTime * 0.5f * 2.5f / ( max( StrokeBleedDuration, 0.05f ) * ease ) );	// にじみやすい所ほど乾くのが遅い

	// このフレームに置く絵の具へ寄せる。乾いた所は強く、濡れた所も少しずつ（引き継いだ絵の具が今の絵から離れすぎると、
	// 視点が動いて新しく画面に入った所との境目が、前のフレームの画面の縁の形で見えてしまう）
	rgb = lerp( rgb, fresh.rgb, 0.04f + ( 1.f - saturate( wet * 2.f ) ) * 0.25f );

	// 置き足す : 濡れた絵の具を、今の上に置く（1 フレームに 1 回だけ）。場所ごとに時刻をずらした周期が来た所と、拍が来たときに選ばれた所
	const float period = max( StrokeBleedPeriod, 0.1f );
	const float phase = style_value_noise( px * 0.003f + 91.f ) * 4.f;	// 場所ごとの時刻のずれ（周期の 4 回分まで。なめらかに変わるので、始まる所が帯のように画面を移っていく）
	const bool is_cycle = floor( Time / period + phase ) != floor( ( Time - StrokeDeltaTime ) / period + phase );
	const bool is_beat = StrokeRepaint > 0.5f && style_value_noise( px * 0.004f + StrokeBeatCount * 7.31f ) > 0.62f;

	[branch]
	if ( StrokeFlowStep < 0.5f && ( is_cycle || is_beat ) )
	{
		rgb = lerp( rgb, fresh.rgb, 0.6f + 0.4f * fresh.a );
		wet = max( max( wet * 0.4f, fresh.a ), 0.6f * saturate( ease ) );
	}

	return float4( rgb, wet );
}

/**
 * 水彩 : 仕上げ。にじませた層に、細かい書き込みを重ねて画面へ
 *
 * 大きな面はにじみと色のたまりで見せ、細部は元の絵の模様の線と、暗い所の細かい斜線で書き込む（遠くの空には書き込まない）
 */
float4 ps_stroke_watercolor_finish( COMMON_POS_UV input ) : SV_Target
{
	const float2 px = input.Position.xy;
	const float2 seed = style_boil_seed();
	float3 c = stroke_wash_at( px ).rgb;

	const float4 nd = style_normal_depth_at( px );

	[branch]
	if ( nd.a < STYLE_FAR && StrokeWatercolorDetail > 0.f && ! stroke_is_foreground( px ) )
	{
		// 模様の線 : 元の絵の明るさの差（ゆらして、ところどころ途切れさせる）
		const float2 q = px + style_wobble( px, seed, 40.f, 1.2f );
		// 暗い線（目地・窓の枠など）: その点の近くの明るさが、周りの輪（3 画素）の明るさより暗い所。明るい粒は拾わない
		float center = 0.f;
		float around = 0.f;

		[unroll]
		for ( int n = 0; n < 8; ++n )
		{
			const float2 d = float2( cos( n * 0.7854f ), sin( n * 0.7854f ) );
			center += style_luma( stroke_reference_at( q + d * 0.7f ) );
			around += style_luma( stroke_reference_at( q + d * 3.f ) );
		}

		float line_value = smoothstep( 0.03f, 0.1f, ( around - center ) / 8.f );
		line_value *= smoothstep( 0.3f, 0.55f, style_value_noise( px * 0.08f + seed * 7.f ) );
		line_value *= 0.6f + 0.4f * style_value_noise( px * 0.9f + seed * 3.f );		// ペンの粒

		// 斜線 : 元の絵の暗い所と陰に、細かく
		const float3 reference = stroke_reference_at( px );
		const float darkness = saturate( ( 1.f - style_luma( reference ) ) * 0.9f + ( 1.f - style_light( nd ) ) * 0.6f - 0.55f );
		const float hatch = style_hatch( px, seed, 0.785f, 5.f ) * smoothstep( 0.1f, 0.3f, darkness );

		// 書き込みの色 : その場所の色を暗くした色（掛け合わせて重ねる）
		const float3 ink = saturate( reference * 0.45f + 0.05f );
		const float amount = saturate( max( line_value * 0.8f, hatch * 0.45f ) * StrokeWatercolorDetail );

		c *= lerp( float3( 1.f, 1.f, 1.f ), ink, amount );
	}

	return float4( c, 1.f );
}

technique11 post_effect_stroke_watercolor_flow
{
	pass main
	{
		SetBlendState( NoBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( NoDepthTest, 0xFFFFFFFF );
		SetVertexShader( CompileShader( vs_4_0, vs_post_effect() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_stroke_watercolor_flow() ) );

		RASTERIZERSTATE = Default;
	}
}

technique11 post_effect_stroke_watercolor_finish
{
	pass main
	{
		SetBlendState( NoBlend, float4( 0.0f, 0.0f, 0.0f, 0.0f ), 0xFFFFFFFF );
		SetDepthStencilState( NoDepthTest, 0xFFFFFFFF );
		SetVertexShader( CompileShader( vs_4_0, vs_post_effect() ) );
		SetHullShader( NULL );
		SetDomainShader( NULL );
		SetGeometryShader( NULL );
		SetPixelShader( CompileShader( ps_4_0, ps_stroke_watercolor_finish() ) );

		RASTERIZERSTATE = Default;
	}
}
