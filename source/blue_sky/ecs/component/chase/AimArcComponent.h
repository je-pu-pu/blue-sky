#pragma once

#include <core/ecs/Component.h>
#include <core/ecs/type.h>
#include <core/graphics/Shader.h>

#include <cstddef>
#include <optional>
#include <vector>

namespace blue_sky::ecs
{

/**
 * 投げる前に見せる、飛ぶ道（宙に並ぶ粒）と、落ちる所の輪
 *
 * 押し続けるほど遠くへ伸びるので、画面の文字や目盛りが無くても、押す長さで強さが変わると分かる
 */
struct AimArcComponent : public core::ecs::Component
{
	std::vector< core::ecs::EntityId > beads;
	core::ecs::EntityId ring = 0;
	core::graphics::ShaderHandle shader;		///< 粒と輪で共通
	float clock = 0.f;

	std::optional< std::size_t > target;		///< 背中のスイッチに当たる道なら、その敵（スイッチが明るく光る）
};

} // namespace blue_sky::ecs
