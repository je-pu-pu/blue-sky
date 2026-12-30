#pragma once

#include <core/ecs/Component.h>

namespace core::ecs
{

/**
 * 太陽の影を落とす物に付けるコンポーネント（SunShadowSystem が読む）
 *
 */
class ShadowCasterComponent : public Component
{
public:
	bool is_static = false;    ///< 作った後に動かさない物。影の絵は 1 回だけ描いて使い回す

}; // class ShadowCasterComponent

} // namespace core::ecs
