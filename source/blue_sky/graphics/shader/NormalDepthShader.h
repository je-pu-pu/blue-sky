#pragma once

#include <blue_sky/graphics/shader/VelocityShader.h>
#include <core/graphics/InstanceBuffer.h>
#include <core/graphics/Mesh.h>

#include <optional>

namespace blue_sky::graphics::shader
{

/**
 * 法線と深度を書き出すシェーダー（手描き風の表現の実験。main.fx の normal_depth）
 *
 * 使う定数（Frame の View・Projection と Object の World）と描き方は VelocityShader と同じなので、テクニックの名前だけ替える。
 * 入力レイアウトは静的メッシュ用の "main"。スキンメッシュは未対応。
 * instanced_effect_technique_name を渡すと、同じ形の物体をまとめて描ける
 */
class NormalDepthShader : public VelocityShader
{
private:
	std::optional< RenderSetting > instanced_setting_;    ///< まとめて描く版

public:
	NormalDepthShader( GraphicsManager* graphics_manager, const char_t* input_layout_name = "main", const char_t* effect_technique_name = "normal_depth", const char_t* instanced_effect_technique_name = nullptr )
		: VelocityShader( graphics_manager, input_layout_name, effect_technique_name )
	{
		if ( instanced_effect_technique_name ) { instanced_setting_.emplace( graphics_manager, input_layout_name, instanced_effect_technique_name ); }
	}

	void reload() override
	{
		VelocityShader::reload();
		if ( instanced_setting_ ) { instanced_setting_->reload(); }
	}

	bool can_render_instanced() const override { return instanced_setting_.has_value(); }

	void render_instanced( const core::graphics::Mesh* mesh, uint_t n, uint_t instance_count, const core::graphics::InstanceBuffer* instance_buffer ) const override
	{
		get_graphics_manager()->set_input_layout( instanced_setting_->get_input_layout() );
		get_graphics_manager()->set_primitive_topology( PrimitiveTopology::TRIANGLE_LIST );
		get_graphics_manager()->render_technique( instanced_setting_->get_effect_technique(), [=, this] {
			get_frame_constant_buffer()->bind_to_all();
			mesh->bind();
			instance_buffer->bind_to_vs();    // pass->apply() の後で結ぶ
			mesh->render_instanced( n, instance_count );
		} );
	}

	NormalDepthShader* clone() const override { return new NormalDepthShader( *this ); }
};

} // namespace blue_sky::graphics::shader
