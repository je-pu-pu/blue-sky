#include "ContactRules.h"

#include <blue_sky/ecs/ObjectRules.h>
#include <blue_sky/GameObjectRef.h>
#include <blue_sky/ecs/EntityObject.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/ObjectBody.h>
#include <blue_sky/ecs/PlayerInventoryObject.h>
#include <blue_sky/ecs/PlayerObject.h>
#include <blue_sky/ecs/component/StaticObjectComponent.h>
#include <blue_sky/ecs/component/PickupComponent.h>
#include <blue_sky/ecs/component/ContactCacheComponent.h>
#include <blue_sky/ecs/component/SwitchComponent.h>
#include <blue_sky/ecs/component/BalloonHoldComponent.h>
#include <blue_sky/ecs/component/RobotBehaviorComponent.h>
#include <blue_sky/ecs/component/PlayerBehaviorComponent.h>

#include <core/ecs/EntityManager.h>

namespace blue_sky::ecs::contact_rules
{

namespace
{

/// スイッチに触れた : 触れた物体の速さが 0.5 以上で、最近（0.5 秒以内）触れていなければ、入・切の切り替えを頼む。触れたら毎回覚え直す
void touch_switch( core::ecs::Entity& entity, core::ecs::Entity& toucher )
{
	auto* cache = entity.get_component< ContactCacheComponent >();

	if ( ! cache )
	{
		return;
	}

	const auto toucher_id = static_cast< core::ecs::EntityId >( toucher.get_id() );

	if ( EntityObject( & toucher ).get_velocity().length() >= 0.5f && ! cache->cache.is_cached( toucher_id ) )
	{
		entity.get_component< SwitchComponent >()->requests.push_back( SwitchComponent::Request::TOGGLE );
	}

	cache->cache.cache( toucher_id, ContactCacheComponent::LifeTime );
}

/// 敵に当たった : 立つ・回る間なら、止まるように頼む
void request_shutdown( RobotBehaviorComponent& robot )
{
	if ( robot.mode == RobotBehaviorComponent::Mode::STAND || robot.mode == RobotBehaviorComponent::Mode::ROTATION )
	{
		robot.is_shutdown_requested = true;
	}
}

} // namespace

void on_collide_with_player( core::ecs::Entity& player, core::ecs::Entity& entity )
{
	PlayerObject behavior( & player );
	PlayerInventoryObject inventory( & player );	// 持ち物（石・拾う物）

	if ( ! behavior.is_valid() )
	{
		return;
	}

	const auto player_id = static_cast< core::ecs::EntityId >( player.get_id() );

	// 動かない物（以前の StaticObject）: 1 組につき 1 回、プレイヤーに知らせる（ロケットで飛んでいれば止まる）
	if ( entity.get_component< StaticObjectComponent >() )
	{
		behavior.on_touch_static_object();
	}

	// 拾う物（以前の Medal・Rocket・Umbrella）: プレイヤーが拾ったら、この物体を死なせる（ロケットは当たりの応答も消す）
	if ( const auto* pickup = entity.get_component< PickupComponent >() )
	{
		if ( inventory.pick_up( pickup->kind ) )
		{
			EntityObject picked( & entity );
			object_rules::kill( entity );

			if ( pickup->disable_contact_on_pickup && picked.get_rigid_body() )
			{
				object_body::set_no_contact_response( * picked.get_rigid_body(), true );
			}
		}
	}

	// 石（以前の Stone）: プレイヤーが拾ったら石を死なせる（プレイヤーは窓口を持っておいて投げる）
	if ( entity.get_component< ThrowableComponent >() )
	{
		if ( inventory.pick_stone( GameObjectRef( entity.get_entity_manager(), nullptr, static_cast< core::ecs::EntityId >( entity.get_id() ) ) ) )
		{
			object_rules::kill( entity );
		}
	}

	// スイッチ（以前の BaseSwitch）: プレイヤーの速さで入・切が変わる
	if ( entity.get_component< SwitchComponent >() )
	{
		touch_switch( entity, player );
	}

	// 風船（以前の Balloon）: つかまれていない風船だけ知らせ、プレイヤーがつかんだら風船をつかませる
	if ( auto* balloon = entity.get_component< BalloonHoldComponent >(); balloon && ! balloon->is_held() )
	{
		if ( behavior.on_touch_balloon( static_cast< core::ecs::EntityId >( entity.get_id() ) ) )
		{
			balloon->holder_id = player_id;		// 手元に付いて行かせるのは BalloonHoldSystem
		}
	}

	// 敵（以前の Robot）: プレイヤーに「追っているか」を知らせ（追う敵に当たると傷つく）、敵は立つ・回る間なら止まる
	if ( auto* robot = entity.get_component< RobotBehaviorComponent >() )
	{
		if ( behavior.on_touch_robot( robot->mode == RobotBehaviorComponent::Mode::CHASE ) )
		{
			request_shutdown( * robot );
		}
	}

	// 梯子（以前の Ladder）: プレイヤーが梯子につかまり、梯子は最近（0.5 秒以内）触れていなければ音を鳴らして覚える
	if ( entity.get_component< LadderComponent >() )
	{
		if ( behavior.on_touch_ladder() )
		{
			if ( auto* cache = entity.get_component< ContactCacheComponent >() )
			{
				if ( ! cache->cache.is_cached( player_id ) )
				{
					sound_request::play( & entity, "ladder-contact" );
				}

				cache->cache.cache( player_id, ContactCacheComponent::LifeTime );
			}
		}
	}
}

void on_collide( core::ecs::Entity& a, core::ecs::Entity& b )
{
	// プレイヤーと物体 : 物体の部品の組み合わせで、プレイヤー（PlayerObject）に知らせる（1 組につき 1 回。以前はプレイヤーが ActiveObject で、on_collide_with_entity_object だった）
	if ( a.get_component< PlayerBehaviorComponent >() )
	{
		on_collide_with_player( a, b );
		return;
	}

	if ( b.get_component< PlayerBehaviorComponent >() )
	{
		on_collide_with_player( b, a );
		return;
	}

	// 石と風船 : 以前は Stone::on_collide_with( GameObject* ) が風船の on_collide_with( Stone* )（今の on_collide_with_stone）を呼び、
	// 風船は割れて音を鳴らした（石は拾わない）。1 組につき 1 回
	auto burst_by_stone = [] ( core::ecs::Entity& balloon, core::ecs::Entity& stone )
	{
		if ( ! balloon.get_component< BalloonHoldComponent >() || ! stone.get_component< ThrowableComponent >() )
		{
			return false;
		}

		EntityObject object( & balloon );
		object_rules::kill( balloon );
		sound_request::play( object.get_entity(), "balloon-burst" );

		return true;
	};

	if ( burst_by_stone( a, b ) || burst_by_stone( b, a ) )
	{
		return;
	}

	// 石と敵 : 以前は Stone::on_collide_with( GameObject* ) が敵の on_collide_with_stone を呼び、
	// 敵は立つ・回る間に、こちらへ飛んでくる石なら止まった（石は拾わない）。1 組につき 1 回
	auto stop_by_stone = [] ( core::ecs::Entity& robot, core::ecs::Entity& stone )
	{
		auto* behavior = robot.get_component< RobotBehaviorComponent >();

		if ( ! behavior || ! stone.get_component< ThrowableComponent >() )
		{
			return false;
		}

		const EntityObject s( & stone );

		if ( object_body::is_moving_to( s.get_location(), s.get_velocity(), EntityObject( & robot ).get_location() ) )
		{
			request_shutdown( * behavior );
		}

		return true;
	};

	if ( stop_by_stone( a, b ) || stop_by_stone( b, a ) )
	{
		return;
	}

	// 以前は Stone::on_collide_with( GameObject* ) がスイッチの on_collide_with( Stone* ) を呼び（1 組につき 1 回）、
	// スイッチ → 石（on_collide_with( BaseSwitch* )）は何もしなかった
	auto press_by_stone = [] ( core::ecs::Entity& s, core::ecs::Entity& stone )
	{
		const auto* switch_component = s.get_component< SwitchComponent >();

		if ( ! switch_component || ! switch_component->is_switched_by_stone || ! stone.get_component< ThrowableComponent >() )
		{
			return false;
		}

		touch_switch( s, stone );

		return true;
	};

	if ( ! press_by_stone( a, b ) )
	{
		press_by_stone( b, a );
	}
}

} // namespace blue_sky::ecs::contact_rules
