#pragma once

#include "Scene.h"
#include <core/graphics/ShaderSlots.h>

#include <blue_sky/graphics/stroke/HumanTouch.h>

#include <cstddef>
#include <memory>

namespace core::graphics
{
	class VertexBuffer;
}

namespace blue_sky
{

/**
 * 2012 年の blue-sky-canvas-3d を再現するシーン
 *
 * 同じモデル（media/canvas_3d）を、同じ筆の歩き方（HumanTouchCanvas）で描く。違いは、円を 1 個ずつでなく帯で描くことだけ。
 * ステージ名（BLUE_SKY_START_STAGE）がモデルの名前なら、それから始める。後ろに ":run1"・":run2"（走りすぎ）、":circle"（当時と同じく円で描く）を付けられる
 */
class Canvas3DScene : public Scene
{
public:
	static inline const char_t* name = "canvas_3d";

	/// human_touch.hlsl の HumanTouchConstantBuffer と同じ並び
	struct ConstantBufferData
	{
		float_t screen_width = 1.f;
		float_t screen_height = 1.f;
		float_t scale = 1.f;
		float_t padding = 0.f;
	};

private:
	std::unique_ptr< ConstantBufferTyped< ConstantBufferData, core::graphics::shader_slot::constant_buffer::BRUSH > > constant_buffer_;
	std::unique_ptr< core::graphics::VertexBuffer > vertex_buffer_;
	std::size_t vertex_buffer_size_ = 0;	///< 頂点バッファに置ける区間の数

	graphics::stroke::HumanTouchModel model_;	///< 回した後の頂点を持つ（当時と同じく、頂点そのものを毎回少しずつ回す）
	int model_index_ = 0;
	graphics::stroke::HumanTouchCanvas canvas_;
	graphics::stroke::HumanTouchOptions options_;

	float_t draw_rate_ = 60.f;				///< 1 秒に描き直す回数
	float_t wait_ = 0.f;					///< 次に描き直すまでの時間
	float_t auto_rotation_ = 0.5f;			///< 1 回に自動で回す角度（度）
	bool is_window_visible_ = false;		///< 調整の窓（F7）
	int run_away_level_ = 0;				///< 筆の走りすぎ（0 : 当時の値・1 : 少し・2 : 大きく）

	float_t walk_milliseconds_ = 0.f;		///< 筆を歩かせるのにかかった時間（ならした値）
	double walk_total_ = 0.0;				///< 同じものの合計（シーンを出るときに平均をログに出す）
	std::size_t walk_count_ = 0;

	void load_model( int index );
	void set_run_away( int level );
	void set_view( bool is_original );
	void rotate( int axis, float_t degree );
	void update_keys();
	void render_window();

public:
	explicit Canvas3DScene( GameMain& game_main );
	~Canvas3DScene() override;

	void update() override;
	void render() override;

	void on_function_key_down( int ) override;

	bool is_clip_cursor_required() override { return false; }
};

} // namespace blue_sky
