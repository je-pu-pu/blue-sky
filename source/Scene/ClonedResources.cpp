#include "ClonedResources.h"

#include <blue_sky/graphics/GraphicsManager.h>

namespace blue_sky
{

ClonedResources::~ClonedResources()
{
	// 解放は、シーンの切り替えの flush_releases でまとめて行われる
	for ( const auto handle : shaders_ )
	{
		if ( auto* shader = graphics_manager_->resolve_shader( handle ) ) { graphics_manager_->destroy_shader( shader ); }
	}

	for ( const auto handle : models_ )
	{
		if ( auto* model = graphics_manager_->resolve_model( handle ) ) { graphics_manager_->release_model( model ); }
	}
}

core::graphics::ModelHandle ClonedResources::add( core::graphics::Model* model )
{
	return models_.emplace_back( graphics_manager_->get_model_handle( model ) );
}

core::graphics::ShaderHandle ClonedResources::add( core::graphics::Shader* shader )
{
	return shaders_.emplace_back( graphics_manager_->get_shader_handle_of( shader ) );
}

} // namespace blue_sky
