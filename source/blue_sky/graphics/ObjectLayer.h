#pragma once

namespace blue_sky::graphics
{

/**
 * 物体の分け方（手描き風の水彩 : 背景だけをにじませ、ほかの物はくっきり描く）
 *
 * 背景は ObjectRenderComponent::is_background（ステージに置く動かない物。ObjectFactory が付ける）
 */
enum class ObjectLayer
{
	ALL,			///< すべて
	BACKGROUND,		///< 背景（ステージに置く動かない物）
	FOREGROUND,		///< 背景でない物（アイテム・敵・プレイヤーなど）
};

} // namespace blue_sky::graphics
