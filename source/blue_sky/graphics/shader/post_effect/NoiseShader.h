#pragma once

#include "../BaseShader.h"
#include "../Shader.h"

namespace blue_sky::graphics::shader::post_effect
{

/**
 * ノイズポストエフェクト用シェーダー
 *
 */
class NoiseShader : public Shader< NoiseShader, core::graphics::shader_slot::constant_buffer::POST_EFFECT >
{
public:
	static inline const ParameterInfoList parameter_info_list = {
		{ ParameterType::INT,	"seed"         },
		{ ParameterType::FLOAT,	"gain",   0.1f },
		{ ParameterType::FLOAT,	"offset"       },
		{ ParameterType::FLOAT,	"size",   5.f  },
		{ ParameterType::FLOAT,	"speed",  5.f  },
	};

public:
	NoiseShader( GraphicsManager* graphics_manager, const char_t* input_layout_name = "2d", const char_t* effect_technique_name = "post_effect_noise" )
		: Shader( graphics_manager, input_layout_name, effect_technique_name, { ShaderStage::PS } )
	{

	}

	NoiseShader* clone() const override { return new NoiseShader( *this ); }

	void render( const Mesh* mesh, uint_t n ) const override
	{
		get_graphics_manager()->set_input_layout( render_setting_.get_input_layout() );
		get_graphics_manager()->set_primitive_topology( PrimitiveTopology::TRIANGLE_LIST );
		get_graphics_manager()->render_technique( render_setting_.get_effect_technique(), [=] { bind(); mesh->render( n ); } );
	}
};


} // namespace blue_sky::graphics::shader::post_effect
