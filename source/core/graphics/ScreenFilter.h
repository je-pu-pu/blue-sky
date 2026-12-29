#pragma once

namespace core::graphics
{

class RenderTarget;

/**
 * 描き終えた絵を、画面に出す前に受け取って加工するもの（手描き風の表現など）
 *
 * RenderSystem は、画面の代わりに get_input_target() へ描く。加工して画面に出すのは、この後に動く System の仕事
 */
class ScreenFilter
{
public:
	virtual ~ScreenFilter() = default;

	/// 絵を受け取る描画先。加工しないとき（切っているとき）は nullptr（画面へ直に描く）
	virtual RenderTarget* get_input_target() = 0;
};

} // namespace core::graphics
