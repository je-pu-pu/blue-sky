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
	std::size_t object = 0;							///< 0 : 品物　1 から : 敵　その後 : 隠れ場所
	core::graphics::ShaderHandle shader;
	core::Color color = core::Color::White;			///< 光っていないときの色
};

} // namespace blue_sky::ecs
