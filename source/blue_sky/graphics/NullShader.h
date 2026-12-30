#pragma once

#include <core/graphics/Shader.h>

namespace blue_sky::graphics
{

/**
 * 何も描かない見た目（モデルの、使わない頂点のまとまりに入れておく）
 */
class NullShader : public core::graphics::Shader
{
public:
	/// GraphicsManager::create_shader は、作るものに必ず自分を渡す
	explicit NullShader( core::graphics::GraphicsManager* ) { }

	NullShader* clone() const override { return new NullShader( *this ); }

	const char_t* get_name() const override { return "null"; }

	/// 何も描かないので、まとめて描くモデルに入っていてもよい
	bool can_render_object_instances() const override { return true; }
};

} // namespace blue_sky::graphics
