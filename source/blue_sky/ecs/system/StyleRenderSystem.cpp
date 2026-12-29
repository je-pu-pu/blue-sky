#include "StyleRenderSystem.h"

#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/graphics/GraphicsManager.h>
#include <blue_sky/ecs/component/StyleForegroundComponent.h>
#include <blue_sky/graphics/StyleLab.h>
#include <blue_sky/graphics/stroke/StrokeBuilder.h>
#include <blue_sky/graphics/shader/NormalDepthShader.h>

#include <core/ecs/system/RenderSystem.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/graphics/Model.h>

namespace blue_sky::ecs
{

using core::ecs::TransformComponent;

StyleRenderSystem::StyleRenderSystem( graphics::GraphicsManager* graphics_manager, graphics::StyleLab* style_lab )
	: graphics_manager_( graphics_manager )
	, style_lab_( style_lab )
{
}

void StyleRenderSystem::update()
{
	style_lab_->end( * this );
}

void StyleRenderSystem::for_each_visible( const std::function< void( const TransformComponent&, const graphics::Model&, core::graphics::ConstantBuffer& ) >& function, graphics::ObjectLayer layer )
{
	const auto camera = graphics_manager_->get_camera_position();
	const auto forward = graphics_manager_->get_camera_forward();

	std::size_t index = 0;

	for ( const auto& i : get_component_list() )
	{
		if ( layer != graphics::ObjectLayer::ALL )
		{
			const bool is_foreground = get_entity_manager()->find( i.first )->get_component< StyleForegroundComponent >() != nullptr;
			if ( is_foreground != ( layer == graphics::ObjectLayer::FOREGROUND ) ) { continue; }
		}

		const auto* transform = std::get< TransformComponent* >( i.second );

		// GraphicsManager はモデルを blue_sky のモデルとして入れている（ResourceResolver::resolve_model と同じ）
		const auto* model = static_cast< const graphics::Model* >( std::get< core::ecs::ModelComponent* >( i.second )->model.get() );

		if ( ! model || ! model->get_mesh() )
		{
			continue;
		}

		// 明らかに後ろにある物は描かない（大きさは、底の中心からいちばん遠い角までの長さで見積もる）
		if ( ( transform->transform.get_position() - camera ).dot( forward ) < - transform->scale.length() )
		{
			continue;
		}

		if ( index == object_constant_buffers_.size() )
		{
			object_constant_buffers_.push_back( graphics_manager_->create_constant_buffer( sizeof( core::ObjectConstantBufferData ), core::ObjectConstantBuffer::SLOT, core::graphics::ConstantBufferUsage::DYNAMIC ) );
		}

		function( * transform, * model, * object_constant_buffers_[ index++ ] );
	}
}

void StyleRenderSystem::render_objects( const char_t* shader_name, graphics::ObjectLayer layer )
{
	const auto* shader = graphics_manager_->get_shader< graphics::shader::NormalDepthShader >( shader_name );

	if ( ! shader )
	{
		return;
	}

	graphics_manager_->get_frame_render_data()->bind_to_all();
	graphics_manager_->set_current_skinning_constant_buffer( nullptr );

	for_each_visible( [&] ( const TransformComponent& transform, const graphics::Model& model, core::graphics::ConstantBuffer& buffer )
	{
		core::ObjectConstantBufferData data;
		data.world = core::ecs::RenderSystem::make_world_matrix( transform );
		buffer.update( & data );

		graphics_manager_->set_current_object_constant_buffer( & buffer );
		shader->render_model( & model );
	}, layer );
}

void StyleRenderSystem::render_normal_depth( graphics::ObjectLayer layer )
{
	render_objects( "normal_depth", layer );
}

void StyleRenderSystem::restore_depth()
{
	render_objects( "normal_depth_write", graphics::ObjectLayer::ALL );
}

void StyleRenderSystem::for_each_stroke_object( const std::function< void( const graphics::StrokeObject& ) >& function, graphics::ObjectLayer layer )
{
	for_each_visible( [&] ( const TransformComponent& transform, const graphics::Model& model, core::graphics::ConstantBuffer& buffer )
	{
		const auto& scale = transform.scale;

		if ( model.is_skin_mesh() || scale.x() <= 0.f || scale.y() <= 0.f || scale.z() <= 0.f )
		{
			return;
		}

		// 引き伸ばした後の大きさ（段に丸める）で筆を作り、丸めたずれだけを行列で伸ばす
		const Vector size( graphics::stroke::round_size( scale.x() ), graphics::stroke::round_size( scale.y() ), graphics::stroke::round_size( scale.z() ) );

		TransformComponent rest;
		rest.transform = transform.transform;
		rest.scale = Vector( scale.x() / size.x(), scale.y() / size.y(), scale.z() / size.z() );

		core::ObjectConstantBufferData data;
		data.world = core::ecs::RenderSystem::make_world_matrix( rest );
		buffer.update( & data );

		function( { model.get_mesh(), size, data.world, & buffer } );
	}, layer );
}

} // namespace blue_sky::ecs
