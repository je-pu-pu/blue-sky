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
	bool is_static = false;    ///< 作った後に動かさない物。全体の影の絵に入れ、遠くでも影を出す

}; // class ShadowCasterComponent

} // namespace core::ecs
