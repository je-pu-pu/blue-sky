#pragma once

#include <core/graphics/Shader.h>
#include <core/graphics/Model.h>
#include <core/graphics/PixelFormat.h>
#include <core/graphics/PrimitiveTopology.h>
#include <core/graphics/ConstantBuffer.h>
#include <core/graphics/DepthTexture.h>
#include <core/graphics/RenderTargetScope.h>
#include <core/graphics/RenderTargetTextureOptions.h>
#include <core/ResourceManager.h>
#include <core/math/Vector.h>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace core::animation
{
	class SkinningAnimationSet;
}

namespace core::graphics
{

class Shader;
class Texture;
class RenderTarget;
class RenderTargetTexture;
class BackBufferTexture;
class ConstantBuffer;
class InstanceBuffer;
class VertexBuffer;

// enum class PrimitiveTopology;
class InputLayout;
class EffectTechnique;
class TextRenderer;

/**
 * グラフィック管理クラス
 */
class GraphicsManager
{
public:
	using Shader						= core::graphics::Shader;

	using Texture						= core::graphics::Texture;
	using RenderTarget					= core::graphics::RenderTarget;
	using RenderTargetTexture			= core::graphics::RenderTargetTexture;
	using BackBufferTexture				= core::graphics::BackBufferTexture;

	using ConstantBuffer				= core::graphics::ConstantBuffer;
	using ConstantBufferUsage			= core::graphics::ConstantBufferUsage;
	using RenderTargetTextureOptions	= core::graphics::RenderTargetTextureOptions;

	using SkinningAnimationSet			= core::animation::SkinningAnimationSet;

	using ModelHandle					= core::graphics::ModelHandle;
	using TextureHandle					= core::ResourceHandle< Texture >;	///< Texture.h の core::graphics::TextureHandle と同じ型

	using ShaderManager					= core::ResourceManager< Shader >;
	using TextureManager				= core::ResourceManager< Texture >;
	using SkinningAnimationSetManager	= core::ResourceManager< SkinningAnimationSet >;

	using PrimitiveTopology				= core::graphics::PrimitiveTopology;
	using InputLayout					= core::graphics::InputLayout;
	using EffectTechnique				= core::graphics::EffectTechnique;

private:
	ShaderManager				shader_manager_;

protected:
	ShaderManager& get_shader_manager() { return shader_manager_; }
	const ShaderManager& get_shader_manager() const { return shader_manager_; }

public:
	GraphicsManager() { }
	virtual ~GraphicsManager() { }

	// Shader（シェーダーのコンストラクタの先頭に自分を渡す。以前シェーダーは core::Service から取っていた）
	template< typename Type, typename ... Args > Type* create_shader( Args ... args ) { return shader_manager_.create< Type >( this, args ... ); }
	template< typename Type, typename ... Args > Type* create_named_shader( const char_t* name, Args ... args ) { return shader_manager_.create_named< Type >( name, this, args ... ); }
	template< typename Type=Shader > Type* get_shader( const char_t* name ) { return shader_manager_.get< Type >( name ); }
	const Shader* find_shader( const char_t* name ) const { return shader_manager_.get_handle( name ).get(); }	///< 描くだけで、値を変えないとき

	/// 名前のシェーダーのハンドル（無ければ空）・ハンドルから引く（解放済み・空なら nullptr）。シェーダーを長く持つ側はハンドルを持つ
	ShaderHandle get_shader_handle( const char_t* name ) const { return shader_manager_.get_handle( name ); }
	Shader* resolve_shader( ShaderHandle h ) const { return h.get(); }
	ShaderHandle get_shader_handle_of( const Shader* s ) const { return shader_manager_.handle_of( s ); }	///< 管理しているシェーダー（clone_shader の結果など）のハンドル
	Shader* clone_shader( const Shader* s ) { Shader* s2 = s->clone(); shader_manager_.add( s2 ); return s2; }
	void destroy_shader( Shader* s ) { shader_manager_.release( s ); }	///< clone_shader・create_shader で作ったシェーダーを、使い終わったら解放する（フレームの終わりに行う）

	const ShaderManager::ResourceList& get_shader_list() const { return shader_manager_.get_resource_list(); }

	/**
	 * 定数バッファを作る
	 *
	 * @param usage 毎フレーム・毎描画で書き換えるもの（オブジェクトごとの world など）は DYNAMIC にする。既定は DEFAULT（以前と同じ）
	 */
	virtual std::unique_ptr< ConstantBuffer > create_constant_buffer( size_t size, int slot, ConstantBufferUsage usage = ConstantBufferUsage::DEFAULT ) = 0;
	virtual std::unique_ptr< InstanceBuffer > create_instance_buffer() = 0;

	/// 奥行きだけを描くテクスチャ（影の絵）を作る。size は 1 辺の画素の数
	virtual std::unique_ptr< DepthTexture > create_depth_texture( uint_t size ) = 0;

	/**
	 * CPU から書き換えられる頂点の置き場を作る（粒子・点の列など、毎フレーム書き換えて描くもの）
	 *
	 * @param vertex_size 1 頂点の大きさ（バイト）
	 * @param vertex_count 置ける頂点の数
	 */
	virtual std::unique_ptr< VertexBuffer > create_dynamic_vertex_buffer( size_t vertex_size, size_t vertex_count ) = 0;

	/// 作ったあと書き換えない頂点の置き場を作る（GPU のメモリに置くので、数が多くても描くたびに送らない。update は使えない）
	virtual std::unique_ptr< VertexBuffer > create_static_vertex_buffer( size_t vertex_size, size_t vertex_count, const void* vertices ) = 0;

	/// CPU から中身を書くテクスチャを作る（MSAA なし・ミップ 1 段。中身は update_texture で書く）
	virtual std::unique_ptr< Texture > create_texture( PixelFormat, uint_t width, uint_t height ) = 0;

	/// create_texture で作ったテクスチャの中身を書く（pixels は 1 行 width 画素を詰めて並べたもの）。
	/// 書けないテクスチャ・形式なら理由をログに出して false
	virtual bool update_texture( Texture*, const void* pixels ) const = 0;

	/**
	 * テクスチャの中身を CPU へ読み戻す（8 ビットの RGBA・BGRA のテクスチャ。行の詰め物は除く。MSAA は解決してから読む）
	 *
	 * 開発用のフレームの保存と Neural NPR の入力に使う。重い（GPU を待つ）ので毎フレームの描画では使わない
	 *
	 * @return 読めたら true（pixels は width * height * 4 バイト）
	 */
	virtual bool read_texture_rgba8( const Texture*, std::vector< std::uint8_t >& pixels, uint_t& width, uint_t& height ) const = 0;

	/// テクスチャ（8 ビットの RGBA・BGRA）を PNG で保存する（不透明にして保存する）。保存できたら true
	virtual bool save_texture_png( const Texture*, const wchar_t* file_name ) const = 0;

	/**
	 * テクスチャの中身をそのままのバイト列で保存する（深度の float・速度の float x2 など。行の詰め物は除く）
	 *
	 * 色の MSAA は解決してから保存する。MSAA の深度は読めないので false
	 */
	virtual bool save_texture_raw( const Texture*, const wchar_t* file_name ) const = 0;


	virtual Texture* load_texture( const char_t* ) = 0;

	/**
	 * モデルのハンドルからモデルを得る（解放済み・空なら nullptr）
	 *
	 * モデルを管理するのは blue_sky の GraphicsManager。core 層（ModelComponent を描くシステムなど）が
	 * blue_sky 層を知らずにハンドルを引けるよう、ここに置く
	 */
	virtual core::graphics::Model* resolve_model( ModelHandle ) const = 0;

	virtual RenderTargetTexture* create_render_target_texture() = 0;
	virtual RenderTargetTexture* create_render_target_texture( PixelFormat ) = 0;

	/// ミップの段数・MSAA を指定して、描画先にできるテクスチャ（画面の大きさ）を作る
	virtual RenderTargetTexture* create_render_target_texture( PixelFormat, const RenderTargetTextureOptions& ) = 0;

	virtual BackBufferTexture* get_back_buffer_texture() = 0;
	virtual void set_render_target( RenderTarget* );
	/// 画面を描く先にする。深度を読むシェーダーで描く間は、with_depth_stencil を false にして深度を外す
	virtual void set_default_render_target( bool with_depth_stencil = true ) = 0;

	/// 今の描く先・奥行き・範囲を覚える。返した物が壊れるときに、元へ戻る
	[[nodiscard]] virtual std::unique_ptr< RenderTargetScope > keep_render_target() = 0;

	virtual void setup_rendering() = 0;
	virtual void render_background() const = 0;

	/// 文字の描画（core 層から文字を描くときに使う。無ければ nullptr）
	virtual TextRenderer* get_text_renderer() const { return nullptr; }

	virtual const InputLayout* get_input_layout( const char_t* ) const = 0;
	virtual EffectTechnique* get_effect_technique( const char_t* ) const = 0;

	virtual void set_input_layout( const char_t* ) const = 0;
	virtual void set_input_layout( const InputLayout* ) const = 0;

	virtual void set_primitive_topology( PrimitiveTopology ) const = 0;

	virtual void render_technique( const char_t*, const std::function< void () >& ) const = 0;
	virtual void render_technique( const EffectTechnique*, const std::function< void () >& ) const = 0;

	virtual void set_current_object_constant_buffer( const ConstantBuffer* ) const = 0;
	virtual void set_current_skinning_constant_buffer( const ConstantBuffer* ) const = 0;

	virtual void set_post_effect_shader( Shader* ) = 0;
	virtual Shader* get_post_effect_shader() const { return nullptr; }
	virtual void render_post_effect( Texture* ) = 0;
	virtual void render_post_effect( Texture*, RenderTarget* ) = 0;

	virtual void clear_debug_bullet() const = 0;
	virtual void render_debug_bullet() const = 0;

	/// 描画回数をカウントする (デバッグ用)
	virtual void count_draw() const = 0;

	// カメラ情報
	virtual Vector get_camera_position() const = 0;
	virtual Vector get_camera_forward() const = 0;

	/// 太陽の光が進む向き（長さ 1）
	virtual Vector get_light_direction() const = 0;

}; // class GraphicsManager

} // namespace core::graphics
