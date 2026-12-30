#include "SunShadowSystem.h"

#include <core/ecs/system/RenderSystem.h>
#include <core/graphics/GraphicsManager.h>
#include <core/graphics/Mesh.h>
#include <core/graphics/Model.h>

namespace core::ecs
{

namespace
{

// sun_shadow.hlsl の register と同じ番号
constexpr int constant_buffer_slot = 11;
constexpr uint_t static_texture_slot = 8, dynamic_texture_slot = 9;

} // namespace

SunShadowSystem::SunShadowSystem( core::graphics::GraphicsManager* graphics_manager, const Vector& lower, const Vector& upper )
	: graphics_manager_( graphics_manager )
	, lower_( lower )
	, upper_( upper )
	, static_texture_( graphics_manager->create_depth_texture( static_size ) )
	, dynamic_texture_( graphics_manager->create_depth_texture( dynamic_size ) )
	, constant_buffer_( graphics_manager->create_constant_buffer( sizeof( ConstantBufferData ), constant_buffer_slot ) )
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
	const Vector light = graphics_manager_->get_light_direction();

	if ( ! light_ || ( * light_ - light ).length() > 0.0001f )
	{
		light_ = light;
		static_view_ = core::graphics::SunView::make_to_cover( light, lower_, upper_ );
		render( * static_texture_, static_view_, true );
	}

	// 見ている方へずらし、前を広く取る
	const Vector forward = graphics_manager_->get_camera_forward();
	const Vector center = graphics_manager_->get_camera_position() + Vector( forward.x(), 0.f, forward.z() ) * ( dynamic_range * 0.35f );
	const auto dynamic_view = static_view_.make_around( center, dynamic_range, dynamic_size );
	render( * dynamic_texture_, dynamic_view, false );
	graphics_manager_->set_default_render_target( false );    // 描く先のままでは、シェーダーから読めない

	ConstantBufferData data;
	data.static_matrix = static_view_.get_matrix();
	data.static_texel_uv = 1.f / static_cast< float_t >( static_size );
	data.static_texel = static_view_.get_texel_size( static_size );
	data.dynamic_matrix = dynamic_view.get_matrix();
	data.dynamic_texel_uv = 1.f / static_cast< float_t >( dynamic_size );
	data.dynamic_texel = dynamic_view.get_texel_size( dynamic_size );

	constant_buffer_->update( & data );
	constant_buffer_->bind_to_ps();
	static_texture_->bind_to_ps( static_texture_slot );
	dynamic_texture_->bind_to_ps( dynamic_texture_slot );
}

void SunShadowSystem::render( core::graphics::DepthTexture& texture, const core::graphics::SunView& view, bool is_static )
{
	const Matrix sun = view.get_matrix();

	for ( auto& [ mesh, matrices ] : matrices_ ) { matrices.clear(); }

	for ( const auto& i : get_component_list() )
	{
		if ( std::get< ShadowCasterComponent* >( i.second )->is_static != is_static ) { continue; }

		if ( const auto* model = graphics_manager_->resolve_model( std::get< ModelComponent* >( i.second )->model ); model && model->get_mesh() )
		{
			matrices_[ model->get_mesh() ].push_back( RenderSystem::make_world_matrix( * std::get< TransformComponent* >( i.second ) ) * sun );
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
