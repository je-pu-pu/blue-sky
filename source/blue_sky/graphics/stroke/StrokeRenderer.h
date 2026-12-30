#pragma once

#include <blue_sky/graphics/ObjectLayer.h>
#include <core/graphics/ShaderSlots.h>
#include <blue_sky/type.h>
#include <blue_sky/graphics/stroke/HandCamera.h>
#include <blue_sky/graphics/stroke/StrokeBuilder.h>

#include <core/AsyncLoader.h>

#include <array>
#include <cstddef>
#include <map>
#include <memory>
#include <vector>

namespace core::graphics
{
	class Texture;
	class VertexBuffer;
}

namespace blue_sky::graphics
{
	class GraphicsManager;
	class StyleObjects;
	class Mesh;
}

namespace blue_sky::graphics::stroke
{

/**
 * 筆の定数（stroke.hlsl の StrokeConstantBuffer と同じ並び）
 */
struct StrokeConstantBufferData
{
	Matrix hand_view[ HandCamera::HAND_COUNT ];
	Matrix reproject;				///< 今の視点のビュー空間 → 前のフレームの視点のビュー空間（水彩 : 前のフレームの絵の具を、今の画面の位置へ引き寄せる）
	float_t width = 13.f;			///< 細かい方の筆の幅（画素）
	float_t lag = 0.f;				///< 手の遅れの強さ（0 なら遅れない）
	float_t max_shift = 60.f;		///< 遅れでずれる長さの上限（画素）
	float_t boil = 1.2f;			///< コマごとの描き直しのずれ（画素）
	float_t boil_rate = 8.f;		///< 1 秒に描き直す回数
	float_t line_width = 4.f;		///< 輪郭の線の太さ（画素）
	float_t line_darkness = 0.7f;	///< 輪郭の線の濃さ
	float_t dry = 0.8f;				///< 毛の筋・かすれの強さ
	float_t color_jitter = 0.16f;	///< 筆ごとの色のむら
	float_t vividness = 1.2f;		///< 彩度
	float_t screen_width = 1.f;		///< 画面の大きさ（画素）
	float_t screen_height = 1.f;
	float_t grass = 0.6f;			///< 上を向いた緑の面の筆のうち、草として立てる割合
	float_t overshoot = 0.4f;		///< 輪郭の線のうち、終点を通り過ぎて走りすぎる割合
	float_t overshoot_size = 36.f;	///< 走りすぎて描く弧の大きさ（画素）
	float_t fill_overshoot = 0.5f;	///< 面を塗る筆の走りすぎ（走りすぎる筆のうち、描く割合）
	float_t beat_strength = 1.f;	///< 曲の拍に反応する強さ（0 なら反応しない。拍の進み具合はフレームの定数の BeatProgress）
	float_t beat_count = 0.f;		///< これまでに来た拍の数（StrokeRenderer::update が BeatProgress から数える）
	float_t drawing = 0.f;			///< コマの番号（輪郭の線と丸まる筆を、コマごとに描き直す。1 秒に boil_rate コマ進み、拍が来た瞬間にも進む）
	float_t wild = 0.f;				///< そのコマを描く荒さ（コマが始まったときの拍の強さ。コマの間は変えない）
	float_t medium = 0.f;			///< 絵の具（0 : ガッシュ・アクリルのように不透明に塗り重ねる、1 : 水彩のように半透明に重ね、にじませる）
	float_t watercolor_opacity = 0.85f;	///< 水彩 : 筆 1 本の濃さ（同じ色の筆は、重ねても 1 本の濃さで止まる）
	float_t watercolor_bleed = 0.6f;	///< 水彩 : にじみ（端のぼけ・ゆらぎ）の強さ
	float_t watercolor_wash = 0.75f;	///< 水彩 : 下塗りの濃さ（0 なら紙の色、1 なら不透明の下塗りと同じ。大きな面は、この一度の塗りで見せる）
	float_t watercolor_detail = 0.8f;	///< 水彩 : 細かい書き込み（元の絵の模様の線・暗い所の斜線）の強さ
	float_t watercolor_flow = 0.7f;		///< 水彩 : にじみで色が混ざる強さ（0 なら混ざらない）
	float_t watercolor_pool = 0.4f;		///< 水彩 : にじみの先に絵の具がたまって濃くなる強さ
	float_t watercolor_fill_ratio = 0.2f;	///< 水彩 : 面を塗る筆のうち、描く割合（少ないほど 1 本を大きく描く）
	float_t repaint = 0.f;					///< 水彩 : このフレームに絵の具を置き直すか（0 : 流すだけ、1 : 拍が来た（いくつかの場所で一斉に置き足す）、2 : 一から置く。StrokeRenderer::update が決める）
	float_t delta_time = 0.f;				///< 水彩 : 前のフレームからの秒数（乾く速さに使う）
	float_t flow_speed = 1.f;				///< 水彩 : 絵の具が流れる速さ（画素 / 1 回の計算）
	float_t bleed_duration = 1.5f;			///< 水彩 : 絵の具を置いてから乾くまでの秒数（拍の間隔より長ければ、拍の間隔に合わせる）
	float_t bleed_period = 2.f;				///< 水彩 : 場所ごとに絵の具を置き足す周期（秒。始まる時刻は場所ごとにずらす）
	float_t dryness = 1.f;					///< 水彩 : 置いてからの乾き具合（0 : 置いた直後、1 : 乾いた。表示用）
	float_t flow_step = 0.f;				///< 水彩 : 1 フレームの中の何回目の計算か（set_flow_step が書く）
	float_t padding_flow = 0.f;
};

static_assert( sizeof( StrokeConstantBufferData ) % 16 == 0, "定数バッファの大きさは 16 バイトの倍数にする" );

/**
 * 見えている物体を、筆 1 本ずつの帯で描く
 *
 * 筆のデータは、メッシュを初めて描くときに面の三角形から作り（StrokeBuilder）、GPU に置いたまま使い回す
 */
class StrokeRenderer
{
private:
	struct StrokeData
	{
		std::vector< Stroke > strokes;
		std::vector< StrokeCell > cells;
	};

	struct StrokeMesh
	{
		std::shared_ptr< const void > source;	///< 元にした面（メッシュが読み直されると別のものになるので、作り直す）
		std::unique_ptr< core::graphics::VertexBuffer > vertex_buffer;
		std::vector< StrokeCell > cells;
	};

	GraphicsManager* graphics_manager_;
	using StrokeMeshKey = std::pair< const Mesh*, std::array< float_t, 3 > >;	///< 形と、筆を作った大きさ
	std::map< StrokeMeshKey, StrokeMesh > stroke_meshes_;
	std::unique_ptr< ConstantBufferTyped< StrokeConstantBufferData, core::graphics::shader_slot::constant_buffer::BRUSH > > constant_buffer_;

	StrokeConstantBufferData data_;
	Matrix last_view_;					///< 前のフレームのビュー行列（水彩の絵の具を引き寄せる）
	bool has_last_view_ = false;
	float_t last_beat_progress_ = 0.f;	///< 前のフレームの BeatProgress（大きく増えたら、拍が来た）
	float_t paint_time_ = 0.f;			///< 水彩 : 絵の具を置き直した時刻
	float_t last_beat_time_ = -100.f;	///< 前の拍の時刻
	float_t beat_interval_ = 0.5f;		///< 拍の間隔の見込み（秒）
	HandCamera hand_camera_;
	float_t last_time_ = 0.f;

	core::AsyncLoader builder_;			///< 筆のデータを作る別のスレッド（できるまでは下塗りだけが見える。最後に置き、破棄では先に止める）

	/// 形の筆のデータ（無ければ作り始め、空のまま返す）
	const StrokeMesh& get_stroke_mesh( const Mesh*, const Vector& size );

	/// 別のスレッドで作ったデータを、GPU に置く
	void store( const StrokeMeshKey&, const std::shared_ptr< const void >& source, StrokeData );

	/// 区画の判定に使う値（区画は 1 フレームに何万回も調べるので、物体ごと・フレームごとに 1 回だけ求めておく）
	struct CellView
	{
		Vector origin, axis_x, axis_y, axis_z;	///< 物体の座標 → ビュー空間（行列の行）
		float_t scale = 1.f;					///< 物体の倍率
		float_t px = 1.f, py = 1.f;				///< 射影の横・縦の倍率
		float_t margin = 1.f;					///< 画面をこの倍率に広げて調べる
		float_t reach_x = 1.f, reach_y = 1.f;	///< 画面の左右・上下の面の、向きの長さ
		float_t width_scale = 1.f;				///< 筆の幅 → 太さの段
	};

	/// 区画を描くか（視野の外・今の距離で使わない太さなら false）。needs_split には、近くて筆を分ける必要があるかを返す
	bool is_cell_visible( const StrokeCell&, const CellView& view, bool& needs_split ) const;

public:
	explicit StrokeRenderer( GraphicsManager* );
	~StrokeRenderer();

	StrokeConstantBufferData& get_data() { return data_; }

	/// 手を今の視点へ向けて動かし、定数を結ぶ（1 フレームに 1 回。下塗りを描く前に呼ぶ）
	void update();

	/// 筆を今の描画先に描く（深度は消してあること）
	/// 描く筆の組（水彩は、面を塗る筆をにじませてから、輪郭の線と丸まる筆を重ねる）
	enum Group { FILL = 1, LINE = 2, ALL = FILL | LINE };

	/**
	 * 見えている物体を筆で描く
	 *
	 * @param objects 物体の一覧
	 * @param groups 描く筆（面を塗る筆・輪郭の線）
	 * @param layer 描く物体（水彩では、背景とほかの物を分けて描く）
	 * @param is_opaque 水彩のときも、不透明の筆で描くか（アイテム・敵などを、背景に埋もれさせない）
	 */
	void render( StyleObjects& objects, const core::graphics::Texture* color, const core::graphics::Texture* normal_depth, int groups = ALL, ObjectLayer layer = ObjectLayer::ALL, bool is_opaque = false );

	/// 水彩 : にじみの計算の、この回に色が届く距離を変えて、定数を送り直す
	void set_flow_step( int step, bool reset );
};

} // namespace blue_sky::graphics::stroke