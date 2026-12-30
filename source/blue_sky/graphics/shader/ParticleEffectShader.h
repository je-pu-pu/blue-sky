#pragma once

#include "Shader.h"
#include <blue_sky/graphics/shader/BaseShader.h>

namespace blue_sky::graphics::shader
{

/**
 * 粒子の効果（煙・土ぼこりなど）を描くシェーダー（media/shader/particle_effect.hlsl）。ParticleEffectSystem が使う
 *
 * テクスチャは 0 番が粒の絵、1 番が画面の深度（MSAA なし）、2 番が画面の深度（MSAA）。1 番と 2 番は、画面に合うほうだけを設定する。
 * 画面の深度を読むので、描画先から深度を外してから描く
 */
class ParticleEffectShader : public Shader< ParticleEffectShader, core::graphics::shader_slot::constant_buffer::EFFECT >
{
public:
	static inline const ParameterInfoList parameter_info_list = {
		{ ParameterType::COLOR, "sun",       1.f },
		{ ParameterType::COLOR, "shade",     0.5f },
		{ ParameterType::FLOAT, "softness",  0.7f },
		{ ParameterType::FLOAT, "near",      1.1f },
		{ ParameterType::FLOAT, "depth_sample_count", 1.f },	// 画面の深度の、1 画素の標本の数（1 番と 2 番のどちらを読むか）
		{ ParameterType::FLOAT, "padding", 0.f },		// 定数バッファの大きさを 16 の倍数にする
	};

	ParticleEffectShader( GraphicsManager* graphics_manager, const char_t* input_layout_name = "sprite", const char_t* effect_technique_name = "particle_effect" )
		: Shader( graphics_manager, input_layout_name, effect_technique_name, { ShaderStage::VS, ShaderStage::PS } )
	{

	}

	ParticleEffectShader* clone() const override { return new ParticleEffectShader( *this ); }

	void bind() const override
	{
		get_frame_constant_buffer()->bind_to_all();

		Shader::bind();
	}
};

} // namespace blue_sky::graphics::shader
