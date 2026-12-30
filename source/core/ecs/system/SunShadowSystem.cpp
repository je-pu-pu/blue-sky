#include "SunShadowSystem.h"

#include <core/ecs/system/RenderSystem.h>
#include <core/graphics/Frustum.h>
#include <core/graphics/GraphicsManager.h>
#include <core/graphics/Mesh.h>
#include <core/graphics/Model.h>
#include <core/graphics/ShaderSlots.h>

namespace core::ecs
{

namespace
{

// sun_shadow.hlsl の register と同じ番号
namespace slot = core::graphics::shader_slot;

} // namespace

SunShadowSystem::SunShadowSystem( core::graphics::GraphicsManager* graphics_manager, const Vector& lower, const Vector& upper )
	: graphics_manager_( graphics_manager )
	, lower_( lower )
	, upper_( upper )
	, near_texture_( graphics_manager->create_depth_texture( near_size ) )
	, whole_texture_( graphics_manager->create_depth_texture( whole_size ) )
	, constant_buffer_( graphics_manager->create_constant_buffer( sizeof( ConstantBufferData ), slot::constant_buffer::SUN_SHADOW ) )
	, instance_buffer_( graphics_manager->create_instance_buffer() )
{
}

SunShadowSystem::~SunShadowSystem()
{
	// 定数は GPU に結ばれたまま残る。次のシーンが、このステージの影を読まないように切る
	const ConstantBufferData off;
	constant_buffer_->update( & off );
}

void SunShadowSystem::update()
{
	auto previous_target = graphics_manager_->keep_render_target();
	const Vector light = graphics_manager_->get_light_direction();

	if ( ! light_ || ( * light_ - light ).length() > 0.0001f )
	{
		light_ = light;
		whole_view_ = core::graphics::SunView::make_to_cover( light, lower_, upper_ );
		render( * whole_texture_, whole_view_, true );
	}

	// 見ている方へずらし、前を広く取る
	const Vector forward = graphics_manager_->get_camera_forward();
	const Vector center = graphics_manager_->get_camera_position() + Vector( forward.x(), 0.f, forward.z() ) * ( near_range * 0.35f );
	const auto near_view = whole_view_.make_around( center, near_range, near_size );
	render( * near_texture_, near_view, false );
	previous_target.reset();    // 描く先のままでは、シェーダーから読めない

	ConstantBufferData data;
	data.near_matrix = near_view.get_matrix();
	data.near_texel_uv = 1.f / static_cast< float_t >( near_size );
	data.near_texel = near_view.get_texel_size( near_size );
	data.whole_matrix = whole_view_.get_matrix();
	data.whole_texel_uv = 1.f / static_cast< float_t >( whole_size );
	data.whole_texel = whole_view_.get_texel_size( whole_size );

	constant_buffer_->update( & data );
	constant_buffer_->bind_to_ps();
	near_texture_->bind_to_ps( slot::texture::SUN_SHADOW_NEAR );
	whole_texture_->bind_to_ps( slot::texture::SUN_SHADOW_WHOLE );
}

void SunShadowSystem::render( core::graphics::DepthTexture& texture, const core::graphics::SunView& view, bool is_static_only )
{
	const Matrix sun = view.get_matrix();
	const auto range = core::graphics::Frustum::from_view_projection( sun );

	for ( auto& [ mesh, matrices ] : matrices_ ) { matrices.clear(); }

	for ( const auto& i : get_component_list() )
	{
		if ( is_static_only && ! std::get< ShadowCasterComponent* >( i.second )->is_static ) { continue; }

		const auto& transform = * std::get< TransformComponent* >( i.second );
		if ( ! range.intersects_sphere( transform.transform.get_position(), RenderSystem::get_reach( transform ) ) ) { continue; }

		if ( const auto* model = graphics_manager_->resolve_model( std::get< ModelComponent* >( i.second )->model ); model && model->get_mesh() )
		{
			matrices_[ model->get_mesh() ].push_back( RenderSystem::make_world_matrix( transform ) * sun );
		}
	}

	texture.begin_rendering();
	graphics_manager_->set_input_layout( "main" );
	graphics_manager_->set_primitive_topology( core::graphics::PrimitiveTopology::TRIANGLE_LIST );

	graphics_manager_->render_technique( "sun_shadow", [&]
	{
		for ( const auto& [ mesh, matrices ] : matrices_ )
		{
			if ( matrices.empty() ) { continue; }

			instance_buffer_->update( matrices.data(), matrices.size() );
			instance_buffer_->bind_to_vs();
			mesh->bind();

			for ( uint_t n = 0; n < mesh->get_rendering_vertex_group_count(); ++n )
			{
				mesh->render_instanced( n, static_cast< uint_t >( matrices.size() ) );
			}
		}
	} );
}

} // namespace core::ecs
