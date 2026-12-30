/**
 * 描き方（technique）を 1 行で書く
 *
 *   TECHNIQUE( 名前, 頂点シェーダー, ピクセルシェーダー, 混ぜ方, 奥行きの扱い, 面の扱い )
 *
 * 混ぜ方・奥行き・面の扱いは、必ず全部書く（書かないと、直前に描いた物の設定を引き継いで、描く順で絵が変わる）。
 * 使える名前は common_state.hlsl。1 つのファイルだけで使う状態は、そのファイルに書く。
 */
#define TECHNIQUE_STATE( blend, depth, rasterizer ) \
	SetBlendState( blend, float4( 0.f, 0.f, 0.f, 0.f ), 0xFFFFFFFF ); \
	SetDepthStencilState( depth, 0xFFFFFFFF ); \
	RASTERIZERSTATE = rasterizer;

#define TECHNIQUE_SHADERS( vs, hs, ds, gs, ps ) \
	SetVertexShader( vs ); \
	SetHullShader( hs ); \
	SetDomainShader( ds ); \
	SetGeometryShader( gs ); \
	SetPixelShader( ps );

/// ふつうの描き方
#define TECHNIQUE( name, vs, ps, blend, depth, rasterizer ) \
	technique11 name { pass main { \
		TECHNIQUE_STATE( blend, depth, rasterizer ) \
		TECHNIQUE_SHADERS( CompileShader( vs_5_0, vs() ), NULL, NULL, NULL, CompileShader( ps_5_0, ps() ) ) \
	} }

/// 幾何シェーダー（点や線から面を作る）を挟む
#define TECHNIQUE_GEOMETRY( name, vs, gs, ps, blend, depth, rasterizer ) \
	technique11 name { pass main { \
		TECHNIQUE_STATE( blend, depth, rasterizer ) \
		TECHNIQUE_SHADERS( CompileShader( vs_5_0, vs() ), NULL, NULL, CompileShader( gs_5_0, gs() ), CompileShader( ps_5_0, ps() ) ) \
	} }

/// 面を細かく分ける（Hull / Domain Shader）
#define TECHNIQUE_TESSELLATION( name, vs, hs, ds, ps, blend, depth, rasterizer ) \
	technique11 name { pass main { \
		TECHNIQUE_STATE( blend, depth, rasterizer ) \
		TECHNIQUE_SHADERS( CompileShader( vs_5_0, vs() ), CompileShader( hs_5_0, hs() ), CompileShader( ds_5_0, ds() ), NULL, CompileShader( ps_5_0, ps() ) ) \
	} }

/// 色を描かず、奥行きだけを書く（影の絵）
#define TECHNIQUE_DEPTH( name, vs, depth, rasterizer ) \
	technique11 name { pass main { \
		TECHNIQUE_STATE( NoBlend, depth, rasterizer ) \
		TECHNIQUE_SHADERS( CompileShader( vs_5_0, vs() ), NULL, NULL, NULL, NULL ) \
	} }
