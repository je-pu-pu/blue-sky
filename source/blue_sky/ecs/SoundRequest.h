#pragma once

#include <core/math/Vector.h>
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

/// 決めた位置で鳴らす（銃口・頭の高さ・物が落ちた所 など）
void play_at( core::ecs::Entity* entity, const char_t* name, const core::math::Vector& position, bool loop = false );

/// 大きさを決めて、物体の位置で鳴らす
void play_at_volume( core::ecs::Entity* entity, const char_t* name, float volume );

/// 鳴っている音の位置を動かす（歩きながら話す声 など。毎フレーム頼む）
void move( core::ecs::Entity* entity, const char_t* name, const core::math::Vector& position );

/// 鳴り続ける音を、位置と大きさを変えながら保つ（毎フレーム頼む。鳴っていなければ鳴らしはじめる）
void keep( core::ecs::Entity* entity, const char_t* name, const core::math::Vector& position, float volume );

/// 止める
void stop( core::ecs::Entity* entity, const char_t* name );

/// だんだん小さくする
void fade_out( core::ecs::Entity* entity, const char_t* name );

/// 全部の物体の、まだ行っていない頼みごとを捨てる（ステージをやり直すとき）
void clear_all( core::ecs::EntityManager& entity_manager );

} // namespace blue_sky::ecs::sound_request
