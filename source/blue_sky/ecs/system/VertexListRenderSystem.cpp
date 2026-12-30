#include "VertexListRenderSystem.h"

#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/ecs/system/ObjectRenderDataSystem.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <algorithm>

namespace blue_sky::ecs
{

void VertexListRenderSystem::update()
{
	for ( auto& i : get_component_list() )
	{
		update_entity( * std::get< core::ecs::TransformComponent* >( i.second ), * std::get< VertexListComponent* >( i.second ) );
	}
}

void VertexListRenderSystem::update_entity( const core::ecs::TransformComponent& transform, VertexListComponent& list ) const
{
	const auto* shader = graphics_manager_->resolve_shader( list.shader );
	const auto vertex_count = list.get_vertex_count();

	if ( ! shader || ! list.is_visible || vertex_count == 0 )
	{
		return;
	}

	if ( vertex_count > list.vertex_capacity )
	{
		list.vertex_capacity = std::max( vertex_count, list.vertex_capacity * 2 );		// 少しずつ増えるたびに作り直さない
		list.vertex_buffer = graphics_manager_->create_dynamic_vertex_buffer( sizeof( float_t ) * list.layout.float_count, list.vertex_capacity );
		list.is_changed = true;
	}

	if ( list.is_changed )
	{
		list.vertex_buffer->update( list.vertices.data(), vertex_count );
		list.is_changed = false;
	}

	ObjectConstantBufferData data;
	data.world = ObjectRenderDataSystem::make_world_matrix( transform.transform );
	data.color = Color::White;

	auto* object_constant_buffer = graphics_manager_->get_shared_object_render_data();
	object_constant_buffer->update( & data );

	graphics_manager_->set_current_object_constant_buffer( object_constant_buffer );
	graphics_manager_->set_current_skinning_constant_buffer( nullptr );

	shader->render( [&] { list.vertex_buffer->draw( vertex_count ); } );
	graphics_manager_->count_draw();
}

} // namespace blue_sky::ecs
