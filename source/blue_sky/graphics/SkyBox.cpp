#include "SkyBox.h"
#include <blue_sky/graphics/Material.h>
#include <blue_sky/graphics/GraphicsManager.h>
#include <core/graphics/GraphicsManager.h>

namespace blue_sky::graphics
{

SkyBox::SkyBox( const char* name )
	: name_( name )
{
	
}

SkyBox::~SkyBox()
{

}

SkyBox::Shader* SkyBox::create_shader( GraphicsManager* graphics_manager ) const
{
	return graphics_manager->create_shader< Material >( "sky_box" );
}

string_t SkyBox::get_texture_file_path_by_texture_name( const char* texture_name ) const
{
	return std::string( "media/model/" ) + name_ + "-" + texture_name + ".png";
}

} // namespace blue_sky::graphics
