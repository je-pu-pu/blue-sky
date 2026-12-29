#pragma once

#include <core/ecs/Component.h>
#include <core/ecs/type.h>

namespace blue_sky::ecs
{

/// 手に持った物の見た目（空き缶は、拾った缶そのもの）
struct HeldItemComponent : public core::ecs::Component
{
	core::ecs::EntityId firework = 0, smoke = 0;
	core::ecs::EntityId slingshot = 0, stone = 0;		///< パチンコと、つがえた石
	core::ecs::EntityId umbrella_shaft = 0, umbrella_canopy = 0;	///< 傘の柄（骨の付く棒と持ち手）と、布と骨（横に縮めると、畳んだ形になる）
	core::ecs::EntityId bands[ 2 ] = {};				///< 左右のゴム（1 辺 1 の箱を伸ばす）
};

} // namespace blue_sky::ecs
