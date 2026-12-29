#pragma once

#include <blue_sky/type.h>

#include <core/graphics/ScreenFilter.h>

#include <functional>
#include <memory>
#include <optional>

namespace core::graphics
{
	class RenderTarget;
	class RenderTargetTexture;
	class Texture;
	class Shader;
}

namespace blue_sky::graphics::stroke
{
	class StrokeRenderer;
}

namespace blue_sky::graphics
{

class GraphicsManager;

/**
 * 手描き風の表現の実験（鉛筆・インク・水彩）
 *
 * 色を中間のテクスチャに描き、物体の法線と深度をもう 1 回描いて別のテクスチャに書き、post_effect_style で画面に出す。
 * 切っているとき（mode が None）は何もしない（描き方は今までと同じ）。
 *
 * 使い方（本編）: begin() → いつもどおり物体・線・背景を描く → end()（画面へ出す）→ UI を描く
 * 使い方（core::ecs::RenderSystem で描くシーン）: RenderSystem に渡し、ecs::StyleRenderSystem をその後に足す
 */
class StyleLab : public core::graphics::ScreenFilter
{
public:
	enum class Mode
	{
		None = -1,
		Pencil = 0,		///< 鉛筆・ペンの線画に薄い塗り
		Ink = 1,		///< インクの線と平らな塗り
		Watercolor = 2,	///< 水彩
		PencilDetail = 3,		///< 鉛筆（テクスチャの細部を残す : 塗りに元の絵を使い、模様を線として描き起こす）
		InkDetail = 4,			///< インク（同上。明るさを段にする）
		WatercolorDetail = 5,	///< 水彩（同上）
		Paint = 6,				///< 筆で塗る（元の絵を見せず、面にくっついた筆だけで絵を作る）
		Focus = 7,				///< 描き込みの濃淡（大きな筆で塗り、模様はところどころだけ描き込む）
		Stroke = 8,				///< 筆を 1 本ずつ描く（面から作った筆のデータを、1 本ずつ曲がった帯で描く。輪郭からはみ出す）
		StrokeLag = 9,			///< 筆を 1 本ずつ描く ＋ 手の遅れ（視点を追いかける「手」で描き、動くと遅れて揺れる）
		StrokeWatercolor = 10,	///< 筆を 1 本ずつ描く（水彩 : 半透明に重ね、にじませる）
	};

	/// 名前（BLUE_SKY_STYLE の値 : pencil・ink・watercolor と、細部を残す版の pencil_detail・ink_detail・watercolor_detail、paint・focus・stroke・stroke_lag・stroke_watercolor）から。知らない名前なら nullopt
	static std::optional< Mode > parse_mode( const string_t& name );

	/// 表示用の名前
	static const char_t* get_mode_name( Mode );

	/// 次の表現（なし → 鉛筆 → 鉛筆（細部） → インク → インク（細部） → 水彩 → 水彩（細部） → 筆で塗る → 描き込みの濃淡 → 筆を 1 本ずつ → 筆を 1 本ずつ＋手の遅れ → なし）
	static Mode get_next_mode( Mode );

	/// 筆を 1 本ずつ描く表現か（画面の後処理ではなく、物体ごとの筆のデータを描く）
	static bool is_stroke_mode( Mode mode ) { return mode == Mode::Stroke || mode == Mode::StrokeLag || mode == Mode::StrokeWatercolor; }

private:
	GraphicsManager* graphics_manager_;
	Mode mode_ = Mode::None;
	bool is_gui_visible_ = false;
	bool is_stroke_supported_ = true;	///< このシーンで、筆を 1 本ずつ描く表現を使えるか

	std::unique_ptr< core::graphics::RenderTargetTexture > color_texture_;
	std::unique_ptr< core::graphics::RenderTargetTexture > normal_depth_texture_;
	std::unique_ptr< stroke::StrokeRenderer > stroke_renderer_;
	std::unique_ptr< core::graphics::Texture > brush_tile_texture_;		///< 下塗りの筆の跡（先に 1 回だけ描く）
	std::unique_ptr< core::graphics::RenderTargetTexture > wash_textures_[ 2 ];	///< 水彩 : このフレームに置く絵の具（下塗りと面を塗る筆。色・a は濡れ具合）
	std::unique_ptr< core::graphics::RenderTargetTexture > flow_textures_[ 2 ];	///< 水彩 : 紙の上の絵の具（前のフレームから引き継いで流す。色・a は濡れ具合）。交互に使う
	std::size_t flow_current_ = 0;		///< flow_textures_ のうち、今の絵の具がある方
	bool is_flow_ready_ = false;		///< flow_textures_ に絵の具を置いたか（まだなら一から置く）
	std::unique_ptr< core::graphics::RenderTargetTexture > foreground_texture_;	///< 水彩 : 背景でない物（アイテム・敵など）の法線と深度。描いた所はにじませず、くっきり描く

	bool is_stroke_mode() const { return is_stroke_mode( mode_ ); }

	void render_strokes();
	void render_watercolor_strokes( core::graphics::Texture* color, core::graphics::Texture* normal_depth, core::graphics::Texture* foreground, core::graphics::Shader* under_shader );

	core::graphics::Shader* get_style_shader() const;

public:
	explicit StyleLab( GraphicsManager* graphics_manager );
	~StyleLab() override;

	/// 筆を 1 本ずつ描く表現を使わないようにする（core::ecs::RenderSystem で描くシーンは、筆のデータの元になる物体の一覧を持たない）
	void disable_stroke_modes() { is_stroke_supported_ = false; }

	Mode get_mode() const { return mode_; }
	void set_mode( Mode );
	bool is_enabled() const { return mode_ != Mode::None; }

	/// 名前で決める（BLUE_SKY_STYLE の値）。知らない名前・使えない表現なら、掛けずにログに出す
	void set_mode_by_name( const string_t& name );

	/// F6 : 次の表現へ（なし も含めて順に回る）・F7 : 調整の窓
	void on_function_key_down( int key );

	void toggle_gui() { is_gui_visible_ = ! is_gui_visible_; }

	/// 描く先を色の中間テクスチャにする（切っているときは何もしない）
	void begin();

	/// 法線と深度を描き、表現を掛けて画面（バックバッファ）に出す。描く先は画面に戻る（切っているときは何もしない）
	void end();

	/// 物体の描き方がシーンごとに違うとき : 向きと距離を描く処理を渡す
	void end( const std::function< void() >& render_normal_depth );

	/// 色の中間テクスチャ（切っているときは nullptr）
	core::graphics::RenderTarget* get_input_target() override;

	/// 調整の窓（imgui。toggle_gui で出したときだけ）
	void render_gui();
};

} // namespace blue_sky::graphics
