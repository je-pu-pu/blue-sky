#pragma once

#include <blue_sky/graphics/shader/VelocityShader.h>

namespace blue_sky::graphics::shader
{

/**
 * 法線と深度を書き出すシェーダー（手描き風の表現の実験。main.fx の normal_depth）
 *
 * 使う定数（Frame の View・Projection と Object の World）と描き方は VelocityShader と同じなので、テクニックの名前だけ替える。
 * 入力レイアウトは静的メッシュ用の "main"。スキンメッシュは未対応
 */
class NormalDepthShader : public VelocityShader
{
public:
	NormalDepthShader( GraphicsManager* graphics_manager, const char_t* input_layout_name = "main", const char_t* effect_technique_name = "normal_depth" )
		: VelocityShader( graphics_manager, input_layout_name, effect_technique_name )
	{ }

	NormalDepthShader* clone() const override { return new NormalDepthShader( *this ); }
};

} // namespace blue_sky::graphics::shader
