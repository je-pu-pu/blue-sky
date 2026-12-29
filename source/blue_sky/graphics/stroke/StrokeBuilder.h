#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace blue_sky::graphics::stroke
{

/**
 * 面の三角形（筆のデータの元）。頂点 3 つと、面の表の向き
 */
struct SurfaceTriangle
{
	using Float3 = std::array< float, 3 >;

	Float3 position[ 3 ];
	Float3 normal;			///< 表の向き（頂点の法線の平均。長さは問わない）
};

/**
 * 筆 1 本のデータ（頂点バッファの並び。入力レイアウト "stroke" と同じにする）
 *
 * 面を塗る筆も、輪郭を引く筆も同じ形で持つ。色は持たず、描くときに元の絵から拾う
 */
struct Stroke
{
	float position[ 3 ];			///< 中心（モデルの座標）
	std::int8_t normal[ 4 ];		///< 面の向き（-127〜127）。4 つ目は、塗りの筆の太さの段（幅の log2 の 12 倍）
	std::int8_t direction[ 4 ];		///< 筆を動かす向き（同上）
	std::uint16_t params[ 4 ];		///< 長さの半分・幅の半分・種（0〜1）・種類（Kind）。半精度の小数
};

/// 筆の種類（Stroke::params[ 3 ]）。塗りは、太さの段の端（それより細い・太い段が無い）を覚えておく
enum Kind : int
{
	KIND_FILL = 0,
	KIND_FILL_FINEST = 1,
	KIND_FILL_COARSEST = 2,
	KIND_FILL_ONLY = 3,			///< 段が 1 つだけ
	KIND_LINE = 10,				///< 輪郭・折れ目の線
	KIND_RUN = 20,				///< 面を塗る筆のうち、終点を通り過ぎて走りすぎるもの（塗りと同じ段の印を足す。20〜23）
};

struct StrokeOptions
{
	float finest_width = 0.05f;		///< いちばん細い筆の幅（モデルの長さ）
	float coarsest_width = 1.6f;		///< いちばん太い筆の幅の上限
	float aspect = 4.f;					///< 筆の長さ ÷ 幅
	float coverage = 1.7f;				///< 1 つの段で面を何重に塗るか（いちばん細い段は、近くではそれだけで塗るので 1.5 倍）
	float overhang = 0.6f;				///< 面の端からはみ出してよい長さ（幅に対する割合）
	float line_segment = 1.6f;			///< 輪郭の線 1 本の長さの上限
	float run_density = 0.02f;			///< 走りすぎる筆の数（同じ段の塗りの筆に対する割合。面の端の近くには、これとは別に置く）
	float run_edge_interval = 14.f;		///< 面の端に置く走りすぎる筆の間隔（幅に対する割合）
	std::size_t max_stroke_count = 1500000;	///< 塗りの筆の数の上限（越えるなら、いちばん細い筆を太くする）
};

/**
 * 面の三角形から筆のデータを作る
 *
 * つながった同じ向きの三角形を 1 つの面とみなし、面ごとに形から向きを決めて（広い壁は横・細い柱は縦・床は長い辺・端の近くは端に沿わせる）、太さの段（2 倍ごと）ごとに筆を敷き詰める。
 * 面の端を越える筆は短くする（少しだけはみ出させる）。面の端と折れ目には輪郭の線を引く。
 * 同じ形からはいつも同じ筆ができる（乱数の種は固定）。並びは、輪郭の線 → 太い段 → 細い段 → 走りすぎる筆
 */
std::vector< Stroke > build_strokes( const std::vector< SurfaceTriangle >& triangles, const StrokeOptions& options = StrokeOptions() );

/// 面を軸ごとに size 倍する（引き伸ばして使う形から、伸ばした後の大きさで筆を作るため）
std::vector< SurfaceTriangle > scale_surface( const std::vector< SurfaceTriangle >& triangles, const SurfaceTriangle::Float3& size );

/// 倍率を 2 の 1/4 乗ごとの段に丸める（近い大きさの物で筆を使い回し、大きさが動く物で作り直しが続かないようにする。ずれは 1 割まで）
float round_size( float size );

/**
 * 筆の区画 : 同じ太さの段で、近くにある筆のまとまり（頂点バッファの中で続いている範囲）
 *
 * 描くときに、視野の外の区画と、今の距離では使わない太さの区画を、まとめて飛ばすために使う
 */
struct StrokeCell
{
	std::size_t first = 0;
	std::size_t count = 0;
	float center[ 3 ] = { 0.f, 0.f, 0.f };	///< 区画の筆を囲む球（筆の長さも含む）
	float radius = 0.f;
	float width = 0.f;						///< 塗りの筆の幅（輪郭の線なら 0）
	bool is_finest = false;					///< これより細い段が無い
	bool is_coarsest = false;				///< これより太い段が無い
	bool is_run = false;					///< 走りすぎる筆の区画
};

/// 筆を区画ごとに並べ替え、区画の一覧を返す
std::vector< StrokeCell > sort_into_cells( std::vector< Stroke >& strokes );

} // namespace blue_sky::graphics::stroke