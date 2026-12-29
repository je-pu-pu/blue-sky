#pragma once

#include <core/graphics/Model.h>
#include <core/graphics/Shader.h>

#include <vector>

namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky
{

/**
 * シーンが複製したモデルとシェーダーの持ち主（シーンが壊れるときに、まとめて解放する）
 *
 * 複製（clone_model・clone_shader）は、作った側が解放しないと GraphicsManager に残り続ける。シーンはこれを 1 つ持ち、
 * 複製したらすぐ add で渡す（以前はシーンごとに一覧とデストラクタを書いていて、書き忘れたシーンでは入るたびに溜まっていた）
 */
class ClonedResources
{
public:
	explicit ClonedResources( graphics::GraphicsManager* graphics_manager ) : graphics_manager_( graphics_manager ) { }
	~ClonedResources();

	ClonedResources( const ClonedResources& ) = delete;
	ClonedResources& operator = ( const ClonedResources& ) = delete;

	core::graphics::ModelHandle add( core::graphics::Model* model );
	core::graphics::ShaderHandle add( core::graphics::Shader* shader );

private:
	graphics::GraphicsManager* graphics_manager_;
	std::vector< core::graphics::ModelHandle > models_;
	std::vector< core::graphics::ShaderHandle > shaders_;
};

} // namespace blue_sky
