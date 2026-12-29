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

#include <algorithm>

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
	if ( ! style_lab_->is_enabled() )
	{
		return;
	}

	collect_visible();
	style_lab_->end( * this );
}

void StyleRenderSystem::collect_visible()
{
	const auto& frame = graphics_manager_->get_frame_render_data()->data();
	const float_t scale_x = ( Vector( 1.f, 0.f, 0.f, 0.f ) * frame.projection ).x();
	const float_t scale_y = ( Vector( 0.f, 1.f, 0.f, 0.f ) * frame.projection ).y();
	constexpr float_t margin = 1.15f;    // 筆は、物の端や手の遅れで、画面の外から少しはみ出してくる

	visible_.clear();
	ready_layers_.clear();

	for ( const auto& i : get_component_list() )
	{
		const auto* transform = std::get< TransformComponent* >( i.second );

		// GraphicsManager はモデルを blue_sky のモデルとして入れている（ResourceResolver::resolve_model と同じ）
		const auto* model = static_cast< const graphics::Model* >( std::get< core::ecs::ModelComponent* >( i.second )->model.get() );

		if ( ! model || ! model->get_mesh() )
		{
			continue;
		}

		const Matrix world = core::ecs::RenderSystem::make_world_matrix( * transform );
		const auto* box = model->is_skin_mesh() ? nullptr : get_box( * model->get_mesh() );    // 骨で動く物は、形の範囲が決まらない

		if ( box && ! graphics::is_box_visible( * box, world * frame.view, scale_x, scale_y, margin ) )
		{
			continue;
		}

		visible_.push_back( { transform, model, world, get_entity_manager()->find( i.first )->get_component< StyleForegroundComponent >() != nullptr } );
	}
}

const graphics::ModelBox* StyleRenderSystem::get_box( const graphics::Mesh& mesh )
{
	const auto& surface = mesh.get_surface();

	if ( ! surface || surface->empty() )
	{
		return nullptr;
	}

	auto& entry = mesh_boxes_[ & mesh ];

	if ( entry.source != surface )
	{
		entry.source = surface;

		float_t lower[ 3 ] = { 1e30f, 1e30f, 1e30f }, upper[ 3 ] = { -1e30f, -1e30f, -1e30f };

		for ( const auto& triangle : * surface )
		{
			for ( const auto& p : triangle.position )
			{
				for ( int axis = 0; axis < 3; ++axis )
				{
					lower[ axis ] = std::min( lower[ axis ], p[ axis ] );
					upper[ axis ] = std::max( upper[ axis ], p[ axis ] );
				}
			}
		}

		entry.box.center = Vector( ( lower[ 0 ] + upper[ 0 ] ) * 0.5f, ( lower[ 1 ] + upper[ 1 ] ) * 0.5f, ( lower[ 2 ] + upper[ 2 ] ) * 0.5f );
		entry.box.half   = Vector( ( upper[ 0 ] - lower[ 0 ] ) * 0.5f, ( upper[ 1 ] - lower[ 1 ] ) * 0.5f, ( upper[ 2 ] - lower[ 2 ] ) * 0.5f );
	}

	return & entry.box;
}

core::graphics::ConstantBuffer& StyleRenderSystem::get_object_constant_buffer( std::size_t index )
{
	while ( index >= object_constant_buffers_.size() )
	{
		object_constant_buffers_.push_back( graphics_manager_->create_constant_buffer( sizeof( core::ObjectConstantBufferData ), core::ObjectConstantBuffer::SLOT, core::graphics::ConstantBufferUsage::DYNAMIC ) );
	}

	return * object_constant_buffers_[ index ];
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

	prepare_batches( layer );

	for ( const auto& [ key, batch ] : batches_ )
	{
		if ( key.first != layer || batch.worlds.empty() )
		{
			continue;
		}

		const auto* mesh = key.second->get_mesh();

		for ( uint_t n = 0; n < mesh->get_rendering_vertex_group_count(); ++n )
		{
			shader->render_instanced( mesh, n, static_cast< uint_t >( batch.worlds.size() ), batch.buffer.get() );
		}
	}
}

void StyleRenderSystem::prepare_batches( graphics::ObjectLayer layer )
{
	// 同じ層は、1 フレームに 2 回描く（法線と深度・深度を戻す）。入れ物の中身は使い回す
	if ( ! ready_layers_.insert( layer ).second )
	{
		return;
	}

	for ( auto& [ key, batch ] : batches_ )
	{
		if ( key.first == layer ) { batch.worlds.clear(); }
	}

	for ( const auto& object : visible_ )
	{
		if ( object.is_in( layer ) ) { batches_[ { layer, object.model } ].worlds.push_back( object.world ); }
	}

	for ( auto& [ key, batch ] : batches_ )
	{
		if ( key.first != layer || batch.worlds.empty() )
		{
			continue;
		}

		if ( ! batch.buffer ) { batch.buffer = graphics_manager_->create_instance_buffer(); }
		batch.buffer->update( batch.worlds.data(), batch.worlds.size() );
	}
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
	std::size_t index = 0;

	for ( const auto& object : visible_ )
	{
		const auto& scale = object.transform->scale;

		if ( ! object.is_in( layer ) || object.model->is_skin_mesh() || scale.x() <= 0.f || scale.y() <= 0.f || scale.z() <= 0.f )
		{
			continue;
		}

		// 引き伸ばした後の大きさ（段に丸める）で筆を作り、丸めたずれだけを行列で伸ばす
		const Vector size( graphics::stroke::round_size( scale.x() ), graphics::stroke::round_size( scale.y() ), graphics::stroke::round_size( scale.z() ) );

		TransformComponent rest;
		rest.transform = object.transform->transform;
		rest.scale = Vector( scale.x() / size.x(), scale.y() / size.y(), scale.z() / size.z() );

		core::ObjectConstantBufferData data;
		data.world = core::ecs::RenderSystem::make_world_matrix( rest );

		auto& buffer = get_object_constant_buffer( index++ );
		buffer.update( & data );

		function( { object.model->get_mesh(), size, data.world, & buffer } );
	}
}

} // namespace blue_sky::ecs
