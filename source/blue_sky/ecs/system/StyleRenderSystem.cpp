#include "StyleRenderSystem.h"

#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/graphics/GraphicsManager.h>
#include <blue_sky/graphics/StyleLab.h>
#include <blue_sky/graphics/shader/NormalDepthShader.h>

#include <core/ecs/system/RenderSystem.h>
#include <core/graphics/Model.h>

namespace blue_sky::ecs
{

StyleRenderSystem::StyleRenderSystem( graphics::GraphicsManager* graphics_manager, graphics::StyleLab* style_lab )
	: graphics_manager_( graphics_manager )
	, style_lab_( style_lab )
	, object_constant_buffer_( graphics_manager->create_constant_buffer( sizeof( core::ObjectConstantBufferData ), core::ObjectConstantBuffer::SLOT, core::graphics::ConstantBufferUsage::DYNAMIC ) )
{
}

void StyleRenderSystem::update()
{
	style_lab_->end( [this] { render_normal_depth(); } );
}

void StyleRenderSystem::render_normal_depth()
{
	const auto* shader = graphics_manager_->get_shader< graphics::shader::NormalDepthShader >( "normal_depth" );

	if ( ! shader )
	{
		return;
	}

	graphics_manager_->get_frame_render_data()->bind_to_all();
	graphics_manager_->set_current_object_constant_buffer( object_constant_buffer_.get() );
	graphics_manager_->set_current_skinning_constant_buffer( nullptr );

	const auto camera = graphics_manager_->get_camera_position();
	const auto forward = graphics_manager_->get_camera_forward();

	for ( const auto& i : get_component_list() )
	{
		const auto* transform = std::get< core::ecs::TransformComponent* >( i.second );
		const auto* model = std::get< core::ecs::ModelComponent* >( i.second )->model.get();

		if ( ! model )
		{
			continue;
		}

		// 明らかに後ろにある物は描かない（大きさは、底の中心からいちばん遠い角までの長さで見積もる）
		if ( ( transform->transform.get_position() - camera ).dot( forward ) < - transform->scale.length() )
		{
			continue;
		}

		core::ObjectConstantBufferData data;
		data.world = core::ecs::RenderSystem::make_world_matrix( * transform );
		object_constant_buffer_->update( & data );

		shader->render_model( model );
	}
}

} // namespace blue_sky::ecs
