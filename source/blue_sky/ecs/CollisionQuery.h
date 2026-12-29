#pragma once

#include <blue_sky/ecs/component/CollisionTraitsComponent.h>

#include <core/ecs/type.h>

#include <optional>

namespace core::ecs { class EntityManager; }

/// 剛体の Entity の番号のタグから、当たりの性質の部品（CollisionTraitsComponent）を引いて判定する（読むだけ）
namespace blue_sky::ecs::collision
{

/**
 * 剛体の当たりの性質を引く（レイの判定・壁の判定が使う）
 *
 * @param entity_manager 引く先（nullptr なら nullptr を返す）
 * @param tag 剛体の Entity の番号のタグ（タグが無い・Entity が消えた・性質を持たないなら nullptr を返す）
 */
const CollisionTraitsComponent* find_traits( const core::ecs::EntityManager* entity_manager, std::optional< core::ecs::EntityId > tag );

/// 剛体にタグがあり、その Entity が消えているか（タグの無い剛体は false）
bool is_vanished( const core::ecs::EntityManager* entity_manager, std::optional< core::ecs::EntityId > tag );

/**
 * 足場・視線のレイが当たる剛体か（以前の ClosestNotMe : 死んだ物・通り抜けられる物・Entity が消えた物を通り抜け、
 * 足場に含めないなら硬くない物も通り抜ける。タグの無い剛体（地面・ステージの当たりの形）には当たる）
 */
bool is_ray_target( const core::ecs::EntityManager* entity_manager, std::optional< core::ecs::EntityId > tag, bool include_soft_footing );

/// 壁・障害物として数える剛体か（以前のプレイヤーの WithoutMeContactResultCallback : Entity が消えた物と、塞がない物を数えない。タグの無い剛体は数える）
bool is_block( const core::ecs::EntityManager* entity_manager, std::optional< core::ecs::EntityId > tag );

} // namespace blue_sky::ecs::collision
