#pragma once

namespace core::graphics
{

/// シェーダーの段階の組（shader_stage の値を | でつなぐ）
using ShaderStages = unsigned int;

namespace shader_stage
{
	constexpr ShaderStages VS = 1 << 0;		///< 頂点
	constexpr ShaderStages HS = 1 << 1;		///< 面を細かく分ける数を決める
	constexpr ShaderStages DS = 1 << 2;		///< 細かく分けた点を置く
	constexpr ShaderStages GS = 1 << 3;		///< 幾何（点や線から面を作る）
	constexpr ShaderStages PS = 1 << 4;		///< ピクセル
}

} // namespace core::graphics
