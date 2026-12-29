#pragma once

#include <blue_sky/GameObjectRef.h>
#include <blue_sky/ecs/EntityObject.h>
#include <blue_sky/ecs/component/PlayerInventoryComponent.h>

#include <optional>

namespace blue_sky::ecs
{

enum class PickupKind;

/**
 * プレイヤーの持ち物（PlayerInventoryComponent）を拾う・選ぶ・使う窓口。使う間だけ作り、持ち続けない
 *
 * 部品への読み書きだけで、毎フレームの更新は無い（なので System ではない）。音はプレイヤーの位置で鳴らす。
 * 持ち物の部品が無ければ、どれも何もしない
 */
struct PlayerInventoryObject
{
	using ItemType = PlayerInventoryComponent::ItemType;

	EntityObject				object;
	PlayerInventoryComponent*	inventory;

	explicit PlayerInventoryObject( core::ecs::Entity* entity );

	void restart();									///< 空にし、望遠鏡を 1 つ持つ

	bool pick_stone( const GameObjectRef& stone );	///< 石を拾う（持ち物があれば true）
	bool pick_up( PickupKind kind );				///< メダル・ロケットを拾う（持ち物があれば true。傘は持ち物にならない）

	void select_prev_item();
	void select_next_item();

	bool use_rocket();								///< ロケットを 1 つ使う（無ければ false。無くなったら選ぶのを戻す）
	std::optional< GameObjectRef > use_stone();		///< 最後に拾った石を 1 つ使う（無くなったら選ぶのを戻す）

private:
	void play_sound( const char_t* name ) const;
};

} // namespace blue_sky::ecs
