#pragma once

#include <core/type.h>

namespace core::ecs { class Entity; class EntityManager; }

/**
 * 物体の音を鳴らす・止めるように頼む
 *
 * SoundComponent に書くだけ。鳴らすのは SoundSystem（SoundComponent を持たない物体・nullptr なら何もしない）。
 * 音は物体ごとではなく名前ごとに 1 つ
 */
namespace blue_sky::ecs::sound_request
{

/**
 * 物体の位置で鳴らす
 *
 * @param loop 繰り返すか
 * @param force 鳴っていても初めから鳴らし直すか（false なら、鳴っている間は何もしない）
 */
void play( core::ecs::Entity* entity, const char_t* name, bool loop = false, bool force = true );

/// 止める
void stop( core::ecs::Entity* entity, const char_t* name );

/// だんだん小さくする
void fade_out( core::ecs::Entity* entity, const char_t* name );

/// 全部の物体の、まだ行っていない頼みごとを捨てる（ステージをやり直すとき）
void clear_all( core::ecs::EntityManager& entity_manager );

} // namespace blue_sky::ecs::sound_request
