#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <vector>

namespace blue_sky::graphics::stroke
{

/**
 * 2012 年の blue-sky-canvas-3d の絵のモデル（面は 4 角形、線は頂点 2 つ。面ごとに色を持つ）
 */
struct HumanTouchModel
{
	using Float3 = std::array< float, 3 >;
	using Color = std::array< std::uint8_t, 3 >;

	struct Face
	{
		std::array< int, 4 > vertex;
		Color color;
	};

	struct Line
	{
		int from;
		int to;
	};

	std::vector< Float3 > vertices;		///< 右が X・下が Y・奥が Z（読むときに OBJ の Y と Z を入れ替え、上下を返す）
	std::vector< Face > faces;
	std::vector< Line > lines;

	/// OBJ を読む（"f 1 2" は線、"c 赤 緑 青" はそれより後の面の色。どちらも当時の独自の書き方）
	static HumanTouchModel load( std::istream& );
};

/**
 * 筆の設定（既定の値は 2012 年版のもの。長さの単位は、縦 480 画素の画面での画素）
 */
struct HumanTouchOptions
{
	float eye[ 3 ] = { 0.f, 0.f, 0.f };
	float eye_far = 10.f;					///< 遠近の強さ（小さいほど強い）

	bool is_face_visible = true;
	bool is_line_visible = true;
	float face_offset = 0.001f;				///< 面を奥へずらす量（既定では箱の裏の線まで見える。0 に近づけると面が線を隠す）

	float vertex_shake = 4.f;				///< 頂点が 1 回ごとに揺れる大きさ
	float vertex_follow = 0.5f;				///< 頂点が 1 回で目標へ近づく割合

	float face_width = 10.f;				///< 面を塗る筆の、置いたときの太さ
	float face_width_plus = 0.08f;			///< 面を塗る筆が、1 歩ごとに太くなる量
	float line_width = 1.f;					///< 線の、置いたときの太さ
	float line_width_plus = 0.1f;			///< 線が、1 歩ごとに太くなる量
	float width_min = 1.f;
	float width_max = 32.f;

	float direction_offset = 0.f;			///< 筆を置くときの向きのずれ（ラジアン。0 でなければ、曲がりながら終点へ向かう）
	float direction_fix = 0.0001f;			///< 1 歩ごとに向きを直す量の、はじめの値
	float direction_fix_plus = 0.00001f;	///< 向きを直す量が、1 歩ごとに増える量（小さいと終点を通り過ぎて、走りすぎる）
	int max_step = 1000;					///< 1 本の筆の歩数の上限
	bool is_circle = false;					///< 当時と同じく、1 歩ごとに円を 1 個描く（比べるため。帯にまとめない）
};

/**
 * 筆が続けて塗った区間（頂点バッファの並び。入力レイアウト "human_touch" と同じにする）
 *
 * 太さが始点から終点へ一定の割合で変わる、両端の丸い帯
 */
struct HumanTouchSegment
{
	float from[ 2 ];
	float to[ 2 ];
	float width[ 2 ];			///< 始点・終点の太さ（直径）
	std::uint8_t color[ 4 ];
};

/**
 * 2012 年の blue-sky-canvas-3d（art::Canvas）の描き方
 *
 * 筆は、向きを少しずつ直しながら 1 歩 1 画素で終点へ歩く。終点を 1 画素以内で通れなければ止まらず、走りすぎて戻ろうとする。
 * ほかの物に隠れた所では筆が浮き（細くなり）、出てくるとまた太くなる。
 * 歩き方と前後の判定は当時のまま。当時は 1 歩ごとに円を 1 個描いたが、ここでは続いた円を 1 つの帯（HumanTouchSegment）にまとめる
 */
class HumanTouchCanvas
{
public:
	struct Statistics
	{
		std::size_t strokes = 0;	///< 筆の数
		std::size_t steps = 0;		///< 筆の歩数
		std::size_t circles = 0;	///< 当時の描き方なら描いた円の数
	};

private:
	using Float3 = HumanTouchModel::Float3;

	/// 前後の判定のます目（16 画素四方に 1 つ）
	struct DepthCell
	{
		float z;
		int id;
	};

	static constexpr int DEPTH_CELL_SIZE = 16;

	float width_ = 720.f;
	float height_ = 480.f;
	int depth_width_ = 0;
	int depth_height_ = 0;

	std::vector< DepthCell > depth_;
	std::vector< Float3 > positions_;			///< 頂点の今の位置（画面の座標。揺れながら目標を追う）
	std::vector< HumanTouchSegment > segments_;
	Statistics statistics_;
	std::uint32_t random_state_ = 2463534242u;

	float random( float range );				///< -range 〜 range
	int random_step();							///< -1・0・1

	bool test_depth( int cell_x, int cell_y, float z, int id );
	void draw_face( const HumanTouchModel::Face&, int id, const HumanTouchOptions& );
	void draw_line( const Float3& from, const Float3& to, int id, float width, float width_plus, const HumanTouchModel::Color&, const HumanTouchOptions& );

public:
	/// 画面の大きさ（当時の画素。縦 480 のまま、横を画面の縦横比に合わせる）
	void set_size( float width, float height );

	/// 頂点の今の位置を捨てる（モデルを替えたとき）
	void reset() { positions_.clear(); }

	/// 1 回分の絵を描き直す
	void draw( const HumanTouchModel& model, const HumanTouchOptions& options );

	const std::vector< HumanTouchSegment >& get_segments() const { return segments_; }
	const Statistics& get_statistics() const { return statistics_; }
};

} // namespace blue_sky::graphics::stroke
