#pragma once

#include <blue_sky/type.h>

namespace blue_sky::graphics
{

/// 物体の形を囲む箱（モデルの座標）
struct ModelBox
{
	Vector center = Vector( 0.f, 0.f, 0.f );
	Vector half   = Vector( 0.f, 0.f, 0.f );
};

/**
 * 箱が、画面に入りうるか（画面の外の物を、描く前に省く）
 *
 * 画面の上下左右の面と、目の後ろだけを見る。入っていないと言い切れるときだけ false
 *
 * @param world_view モデルの座標 → ビュー空間
 * @param scale_x・scale_y 射影行列の (1,1)・(2,2)
 * @param margin 画面をこの倍率に広げて調べる
 */
bool is_box_visible( const ModelBox& box, const Matrix& world_view, float_t scale_x, float_t scale_y, float_t margin );

} // namespace blue_sky::graphics
