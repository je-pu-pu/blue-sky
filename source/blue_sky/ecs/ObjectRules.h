#pragma once

namespace core::ecs { class Entity; }

/**
 * 物体の、種類ごとの決まり（やり直す・死なせる・目標地点に着いた）
 *
 * どの物体にも共通の操作は EntityObject に、コンポーネントごとの決まりはここに置く（当たりの決まりは ContactRules.h）。
 * コンポーネントに新しい決まりを足すときは、ObjectRules.cpp に小さい関数を 1 つ書き、一覧に並べる
 */
namespace blue_sky::ecs::object_rules
{

/// 物体を始めの状態に戻し、持っているコンポーネントごとの決まりを行う
void restart( core::ecs::Entity& entity );

/// 物体を死なせる（プレイヤーは倒れ、風船は影響の無い所へ退く。ほかの物は、当たりを起こさず、描かない）
void kill( core::ecs::Entity& entity );

/// 物体が目標地点に着いた（少女は止まり、そこが浮く中心になる。ほかの物はすることが無い）
void arrive_at_target( core::ecs::Entity& entity );

} // namespace blue_sky::ecs::object_rules
