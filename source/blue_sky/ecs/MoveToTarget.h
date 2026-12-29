#pragma once

#include <core/ecs/type.h>
#include <core/type.h>

namespace core::ecs { class Entity; class EntityManager; }

/**
 * 物体を目標地点・目標の向きへ動かすように頼む
 *
 * 目標の部品（TargetLocationComponent・TargetDirectionComponent）を付けるだけ。動かして、着いたら外すのは MoveToTargetSystem。
 * 動かされる物体は TargetMoverComponent を持つこと（無い・entity が nullptr なら何もせず false を返す）
 */
namespace blue_sky::ecs::move_to_target
{

/// 目標の位置に着いたか（残りが 0.1 未満か、このフレームで進める距離 speed × delta_time 以内）
bool is_location_reached( float_t distance, float_t speed, float_t delta_time );

/// 目標地点を設定する（既にあれば置き換える）
bool set_location( core::ecs::Entity* entity, const core::Vector& location, float_t speed );

/// 決まった向きを追わせる（物体の方向を追っていたらやめる）
bool set_direction( core::ecs::Entity* entity, float_t degree, float_t speed );

/// ほかの物体（target_id）の方向を追わせる（決まった向きを追っていたらやめる）
bool set_direction_to_entity( core::ecs::Entity* entity, core::ecs::EntityId target_id, float_t speed );

/// 全部の物体の目標（地点・向き）を捨てる（ステージをやり直すとき）
void clear_all( core::ecs::EntityManager& entity_manager );

} // namespace blue_sky::ecs::move_to_target
