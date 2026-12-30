#pragma once

#include "Shader.h"
#include <blue_sky/graphics/shader/BaseShader.h>
#include <core/graphics/InstanceBuffer.h>
#include <core/graphics/Mesh.h>

namespace blue_sky::graphics::shader
{

/**
 * 箱にテクスチャを貼るシェーダー（media/shader/box_surface.hlsl）
 *
 * テクスチャは 0 番が横の面、1 番が上と下の面。両方を設定してから使う
 */
class BoxSurfaceShader : public Shader< BoxSurfaceShader, core::graphics::shader_slot::constant_buffer::EFFECT >
{
private:
	RenderSetting instanced_setting_;    ///< まとめて描く版

public:
	static inline const ParameterInfoList parameter_info_list = {
		{ ParameterType::COLOR, "color", 1.f },
		{ ParameterType::FLOAT, "tile",  1.f },
		{ ParameterType::FLOAT, "fit",   0.f },		// 0 : 世界の座標で続ける　1 : 割り切れる数だけ並べる　2 : 1 面に 1 枚　3 : モデルの UV（箱でない物）　4 : 室外機　5 : 縦は、世界の高さで階にそろえる
		{ ParameterType::FLOAT, "grime", 0.f },
		{ ParameterType::FLOAT, "storey", 0.f },	// 建物の 1 階ぶんの高さ (m)。0 なら縦も tile
		{ ParameterType::FLOAT, "weather", 0.f },	// 広い壁の、年月のむら (0..1)
	};

	BoxSurfaceShader( GraphicsManager* graphics_manager, const char_t* input_layout_name = "main", const char_t* effect_technique_name = "box_surface" )
		: Shader( graphics_manager, input_layout_name, effect_technique_name, { ShaderStage::VS, ShaderStage::PS } )
		, instanced_setting_( graphics_manager, input_layout_name, "box_surface_instanced" )
	{

	}

	BoxSurfaceShader* clone() const override { return new BoxSurfaceShader( *this ); }

	void reload() override
	{
		Shader::reload();
		instanced_setting_.reload();
	}

	bool can_render_instanced() const override { return true; }

	/// 同じ模様の箱を、まとめて描く
	void render_instanced( const core::graphics::Mesh* mesh, uint_t n, uint_t instance_count, const core::graphics::InstanceBuffer* instance_buffer ) const override
	{
		for ( const auto& t : textures_ ) { if ( is_texture_lost( t ) ) { return; } }

		update();
		get_graphics_manager()->set_input_layout( instanced_setting_.get_input_layout() );
		get_graphics_manager()->set_primitive_topology( PrimitiveTopology::TRIANGLE_LIST );
		get_graphics_manager()->render_technique( instanced_setting_.get_effect_technique(), [=, this] {
			bind();
			mesh->bind();
			instance_buffer->bind_to_vs();    // pass->apply() の後で結ぶ
			mesh->render_instanced( n, instance_count );
		} );
	}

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
