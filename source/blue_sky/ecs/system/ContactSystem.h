#pragma once

#include <core/ecs/System.h>
#include <blue_sky/ecs/ContactEventList.h>
#include <blue_sky/ecs/component/CollisionTraitsComponent.h>
#include <blue_sky/ecs/component/PlayerBehaviorComponent.h>

namespace blue_sky { struct GameObjectContext; }

namespace blue_sky::ecs
{

/**
 * プレイヤーに接している物体との当たりを起こす
 *
 * 接している組を物理の世界から集め、部品の組み合わせの決まり（ecs::contact_rules）を当てる。
 * 決まりは部品への読み書きだけで、ほかの System を呼ばない（スイッチ・敵には部品で頼む）
 */
class PlayerContactSystem : public core::ecs::System< PlayerBehaviorComponent >, private CollisionEventHandler
{
private:
	const GameObjectContext*	context_;

	void on_collide_with_ground( core::ecs::EntityId ) override { }		///< 地面との当たりでは何も起こさない
	void on_collide( core::ecs::EntityId a, core::ecs::EntityId b ) override;

public:
	explicit PlayerContactSystem( const GameObjectContext* context ) : context_( context ) { }

	void update() override;
};

/// 世界の中でめり込んでいる物体どうしの当たりを全部起こす（起こし方は PlayerContactSystem と同じ）
class ContactSystem : public core::ecs::System< CollisionTraitsComponent >, private CollisionEventHandler
{
private:
	const GameObjectContext*	context_;

	void on_collide_with_ground( core::ecs::EntityId ) override { }
	void on_collide( core::ecs::EntityId a, core::ecs::EntityId b ) override;

public:
	explicit ContactSystem( const GameObjectContext* context ) : context_( context ) { }

	void update() override;
};

} // namespace blue_sky::ecs
