#pragma once

#include <core/ecs/Component.h>
#include <core/type.h>
#include <core/graphics/Shader.h>

#include <cstddef>

namespace blue_sky::ecs
{

/// 働きかけられる物の一部。見ている物は、表面が温かく明るくなり、輪郭に柔らかい光がにじむ（FocusComponent::glow）
struct GlowComponent : public core::ecs::Component
{
	std::size_t object = 0;							///< 0 : 品物　1 から : 敵　その後 : 隠れ場所、空き缶、石
	core::graphics::ShaderHandle shader;
	float bottom = 0.f;								///< モデルの底の高さ（1 辺 1 のとき。箱は 0、真ん中が原点なら -0.5）
	float idle = 0.f;								///< 見ていないときの光り具合 (0..1)。拾える道具は、遠くからでも気づくよう、ゆっくり明滅する
	core::Color color = core::Color::White;			///< 光っていないときの色
};

} // namespace blue_sky::ecs
