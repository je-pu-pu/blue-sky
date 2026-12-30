#pragma once

/**
 * シェーダーのレジスタの番号の表
 *
 * C++ 側の番号は、ここだけに書く。シェーダー（media/shader の register( bN )・register( tN )）と食い違うと、
 * エラーにならずに違うデータを読むので、test/graphics/ShaderSlotsTest.cpp が両方を照らし合わせる。
 *
 * 同じ番号を 2 つの用途で使えるのは、同時に結ばれない物どうしだけ（描くたびに結び直す EFFECT など）。
 */
namespace core::graphics::shader_slot
{

/// 定数バッファ（register( bN )）
namespace constant_buffer
{
	constexpr int GAME = 0;						///< ゲーム全体
	constexpr int POST_EFFECT = 0;				///< 画面全体に掛ける効果のパラメータ（GAME を使わない）
	constexpr int FRAME = 1;					///< フレームごと（カメラ・光）
	constexpr int OBJECT = 2;					///< 物体ごと
	constexpr int TEXT = 3;						///< 文字
	constexpr int FRAME_DRAWING = 4;			///< フレームごと（線・紙）
	constexpr int BONE = 5;						///< 骨
	constexpr int OBJECT_INSTANCE_OFFSET = 6;	///< まとめ描きの、先頭の位置
	constexpr int BRUSH = 7;					///< 筆で描く表現
	constexpr int EFFECT = 10;					///< シェーダーごとのパラメータ（描くたびに結ぶ）
	constexpr int SHADOW_MAP = 10;				///< 本編の、段分けの影
	constexpr int SUN_SHADOW = 11;				///< 太陽の影
	constexpr int SPRITE = 13;					///< 2D の絵と文字の変換
}

/// テクスチャ・構造化バッファ（register( tN )）
namespace texture
{
	constexpr unsigned int COLOR = 0;					///< 物の色・元の絵
	constexpr unsigned int SHADOW_MAP = 1;				///< 本編の、段分けの影
	constexpr unsigned int BRUSH_NORMAL_DEPTH = 1;		///< 筆で描く表現が読む、面の向きと奥行き
	constexpr unsigned int PEN = 1;						///< 線を描くペン先
	constexpr unsigned int PAPER = 2;					///< 紙の質感
	constexpr unsigned int MATCAP = 3;					///< 面の向きで引く色（Matcap）
	constexpr unsigned int DISPLACEMENT = 4;			///< 面を押し出す高さ
	constexpr unsigned int NORMAL = 5;					///< 面の細かい向き
	constexpr unsigned int SUN_SHADOW_NEAR = 8;			///< 太陽の影（近く）
	constexpr unsigned int SUN_SHADOW_WHOLE = 9;		///< 太陽の影（全体）
	constexpr unsigned int IMAGE_COUNT = 10;			///< ここより前が画像。後は物体ごとのデータの表
	constexpr unsigned int INSTANCE = 10;				///< まとめ描きの、変換の表
	constexpr unsigned int OBJECT_INSTANCE = 11;		///< 物体の定数の表
	constexpr unsigned int OBJECT_INSTANCE_INDEX = 12;	///< 物体の番号の表（OBJECT_INSTANCE の次。2 つ続けて結ぶ）
}

static_assert( texture::OBJECT_INSTANCE_INDEX == texture::OBJECT_INSTANCE + 1 );

} // namespace core::graphics::shader_slot
