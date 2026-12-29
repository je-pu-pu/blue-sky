#pragma once

#include "Shader.h"
#include <blue_sky/graphics/shader/BaseShader.h>

namespace blue_sky::graphics::shader
{

/**
 * 箱にテクスチャを貼るシェーダー（media/shader/box_surface.hlsl）
 *
 * テクスチャは 0 番が横の面、1 番が上と下の面。両方を設定してから使う
 */
class BoxSurfaceShader : public Shader< BoxSurfaceShader, 10 >
{
public:
	static inline const ParameterInfoList parameter_info_list = {
		{ ParameterType::COLOR, "color", 1.f },
		{ ParameterType::FLOAT, "tile",  1.f },
		{ ParameterType::FLOAT, "fit",   0.f },		// 0 : 世界の座標で続ける　1 : 割り切れる数だけ並べる　2 : 1 面に 1 枚　3 : モデルの UV（箱でない物）
		{ ParameterType::FLOAT, "grime", 0.f },
		{ ParameterType::FLOAT, "padding", 0.f },	// 定数バッファの大きさを 16 の倍数にする
	};

	BoxSurfaceShader( GraphicsManager* graphics_manager, const char_t* input_layout_name = "main", const char_t* effect_technique_name = "box_surface" )
		: Shader( graphics_manager, input_layout_name, effect_technique_name, { ShaderStage::VS, ShaderStage::PS } )
	{

	}

	BoxSurfaceShader* clone() const override { return new BoxSurfaceShader( *this ); }

	void bind() const override
	{
		get_game_constant_buffer()->bind_to_all();
		get_frame_constant_buffer()->bind_to_all();
		get_frame_drawing_constant_buffer()->bind_to_all();

		get_object_constant_buffer()->bind_to_vs();

		Shader::bind();
	}
};

} // namespace blue_sky::graphics::shader
