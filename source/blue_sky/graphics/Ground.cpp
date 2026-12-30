#include "Ground.h"
#include <blue_sky/graphics/Material.h>
#include <blue_sky/graphics/GraphicsManager.h>
#include <core/graphics/GraphicsManager.h>

namespace blue_sky::graphics
{

Ground::Shader* Ground::create_shader( GraphicsManager* graphics_manager ) const
{
	return graphics_manager->create_shader< Material >( "ground" );
}

} // namespace blue_sky::graphics
