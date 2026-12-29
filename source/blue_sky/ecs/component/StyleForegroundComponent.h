#pragma once

#include <core/ecs/Component.h>

namespace blue_sky::ecs
{

/// 手描き風の表現で、背景に埋もれさせない物の印（敵・品物・仕掛けなど。水彩ではにじませず、くっきり描く）
struct StyleForegroundComponent : public core::ecs::Component
{
};

} // namespace blue_sky::ecs
