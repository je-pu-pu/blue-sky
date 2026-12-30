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

/**
 * 物体の描き方を、ふつうの版（名前）・骨で動く版（名前_skin）・同じ物をまとめて描く版（名前_instanced）の 3 つ作る
 *
 *   TECHNIQUE_OBJECT( 名前, 出力の型, 頂点から出力を作る関数, ピクセルシェーダー, 混ぜ方, 奥行きの扱い, 面の扱い )
 *
 * 頂点から出力を作る関数は、世界に置いた頂点（object_vertex.hlsl の OBJECT_VERTEX）を受け取る
 */
#define TECHNIQUE_OBJECT( name, output, make, ps, blend, depth, rasterizer ) \
	OBJECT_VERTEX_SHADERS( name, output, make ) \
	TECHNIQUE( name, vs_##name, ps, blend, depth, rasterizer ) \
	TECHNIQUE( name##_skin, vs_##name##_skin, ps, blend, depth, rasterizer ) \
	TECHNIQUE( name##_instanced, vs_##name##_instanced, ps, blend, depth, rasterizer )

#define OBJECT_VERTEX_SHADERS( name, output, make ) \
	output vs_##name( COMMON_POS_NORM_UV input ) { return make( get_object_vertex( input ) ); } \
	output vs_##name##_skin( VS_SKIN_INPUT input ) { return make( get_object_vertex( input ) ); } \
	output vs_##name##_instanced( COMMON_POS_NORM_UV input, uint instance_id : SV_InstanceID ) { return make( get_object_vertex( input, instance_id ) ); }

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
