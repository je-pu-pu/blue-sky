#pragma once

#include "Shader.h"
#include <blue_sky/graphics/shader/BaseShader.h>

namespace blue_sky::graphics::shader
{

/**
 * 光っている物のにじみを描くシェーダー（media/shader/halo.hlsl）。HaloRenderSystem が使う
 *
 * テクスチャは 1 番が画面の深度（MSAA なし）、2 番が画面の深度（MSAA）。画面に合うほうだけを設定する。
 * 画面の深度を読むので、描画先から深度を外してから描く
 */
class HaloShader : public Shader< HaloShader, core::graphics::shader_slot::constant_buffer::EFFECT >
{
public:
	static inline const ParameterInfoList parameter_info_list = {
		{ ParameterType::FLOAT, "core",     0.1f },	// 芯の太さ（にじむ幅を 1 とする）
		{ ParameterType::FLOAT, "softness", 0.12f },	// 物との境目をぼかす厚み (m)
		{ ParameterType::FLOAT, "bias",     0.12f },	// この分だけ手前にあることにする (m)。光っている物そのものに隠れないように
		{ ParameterType::FLOAT, "depth_sample_count", 1.f },	// 画面の深度の、1 画素の標本の数（1 番と 2 番のどちらを読むか）
		{ ParameterType::FLOAT, "half_width", 0.f, 0.f, 10.f },	// 光る面の幅の半分（にじむ幅を 1 とする）。0 なら線か点
	};

	HaloShader( GraphicsManager* graphics_manager, const char_t* input_layout_name = "sprite", const char_t* effect_technique_name = "halo" )
		: Shader( graphics_manager, input_layout_name, effect_technique_name, { ShaderStage::VS, ShaderStage::PS } )
	{

	}

	HaloShader* clone() const override { return new HaloShader( *this ); }

	void bind() const override
	{
		get_frame_constant_buffer()->bind_to_all();

		Shader::bind();
	}
};

} // namespace blue_sky::graphics::shader
