#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace blue_sky::graphics::stroke
{

/**
 * 筆の跡を先に描いておく絵（上下左右につながる。stroke.hlsl の stroke_tile_layer が読む）
 *
 * 画面の筆（style.hlsl の style_stroke_layer）は、画素ごとに周りの筆 15 本を調べて、いちばん上の 1 本を決める。
 * 同じ計算を先に済ませておけば、描くときは 1 回読むだけでよい。
 *
 * ます目 1 つに筆を 1 本置き、画素ごとに「どのます目の筆か・濃さ・筆の中心のずれ」を書く（RGBA 8 ビット）
 *   R : 筆のます目（0 なら筆が無い。1 + ( 縦のずれ + 2 ) * 3 + ( 横のずれ + 1 )）
 *   G : 濃さ
 *   B・A : 筆の中心の、ます目の中心からのずれ（ます目の大きさを 1 として、-1〜1）
 * コマごとの描き直しのために、少しずつずらした VARIANT_COUNT 通りを縦に並べる
 */
struct BrushTile
{
	static constexpr int WIDTH_TEXELS = 20;		///< 筆の幅
	static constexpr int CELL_WIDTH = 100;		///< ます目の大きさ（画素）: 幅の 5 倍 × 0.8 倍
	static constexpr int CELL_HEIGHT = 16;
	static constexpr int COLUMNS = 10;			///< ます目の数
	static constexpr int ROWS = 16;
	static constexpr int VARIANT_COUNT = 4;

	static constexpr int WIDTH = CELL_WIDTH * COLUMNS;
	static constexpr int VARIANT_HEIGHT = CELL_HEIGHT * ROWS;
	static constexpr int HEIGHT = VARIANT_HEIGHT * VARIANT_COUNT;

	std::vector< std::uint8_t > pixels;		///< WIDTH × HEIGHT × 4

	/// 描く（いつも同じ絵になる）
	static BrushTile build();

	const std::uint8_t* at( int x, int y ) const { return & pixels[ ( static_cast< std::size_t >( y ) * WIDTH + x ) * 4 ]; }
};

} // namespace blue_sky::graphics::stroke
