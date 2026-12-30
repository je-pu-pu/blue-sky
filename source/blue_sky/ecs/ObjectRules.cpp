#include "ObjectRules.h"

#include <blue_sky/ecs/EntityObject.h>
#include <blue_sky/ecs/ObjectBody.h>
#include <blue_sky/ecs/PlayerInventoryObject.h>
#include <blue_sky/ecs/PlayerObject.h>
#include <blue_sky/ecs/component/AnimationComponent.h>
#include <blue_sky/ecs/component/BalloonHoldComponent.h>
#include <blue_sky/ecs/component/ContactCacheComponent.h>
#include <blue_sky/ecs/component/FlickerComponent.h>
#include <blue_sky/ecs/component/GirlComponent.h>
#include <blue_sky/ecs/component/PatrolComponent.h>
#include <blue_sky/ecs/component/PickupComponent.h>
#include <blue_sky/ecs/component/RobotBehaviorComponent.h>
#include <blue_sky/ecs/component/SwitchComponent.h>

#include <core/animation/AnimationPlayer.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/RigidBody.h>

namespace blue_sky::ecs::object_rules
{

namespace
{

/// コンポーネントを持つ物体にだけ、決まりを行う
template< typename Component, void ( *Function )( EntityObject&, Component& ) >
void apply( EntityObject& object )
{
	if ( auto* component = object.get_entity()->get_component< Component >() )
	{
		Function( object, * component );
	}
}

/// 拾う物 : 拾われたときに消した当たりの応答を戻す
void restart_pickup( EntityObject& object, PickupComponent& pickup )
{
	if ( auto* body = object.get_rigid_body(); body && pickup.disable_contact_on_pickup )
	{
		object_body::set_no_contact_response( * body, false );
	}
}

/// 投げる物 : 薄い壁を貫通しないようにする（Bullet の連続衝突判定）
void restart_throwable( EntityObject& object, ThrowableComponent& throwable )
{
	if ( auto* body = object.get_rigid_body() )
	{
		body->set_ccd( throwable.ccd_swept_sphere_radius, throwable.ccd_motion_threshold );
	}
}

/// スイッチ : 切 に戻る。見た目の動く物は "Off" のアニメーションにする
void restart_switch( EntityObject& object, SwitchComponent& s )
{
	s.state = SwitchComponent::State::OFF;
	s.requests.clear();

	if ( s.has_feedback )
	{
		object.play_animation( "Off", false, false );
	}
}

/// 最近触れた物体を忘れる
void restart_contact_cache( EntityObject&, ContactCacheComponent& cache )
{
	cache.cache.clear();
}

/// 風船 : つかまれていない状態に戻る
void restart_balloon( EntityObject&, BalloonHoldComponent& balloon )
{
	balloon.holder_id.reset();
}

/// ゆらぎの大きさを戻す
void restart_flicker( EntityObject&, FlickerComponent& flicker )
{
	flicker.scale = 1.f;
}

/// 少女 : 立ち、浮く中心は始めの位置
void restart_girl( EntityObject& object, GirlComponent& girl )
{
	girl.mode = GirlComponent::Mode::STAND;
	object.play_animation( "Stand", true, true );
	girl.float_base_location = object.get_start_location();
}

/// 敵 : 立ち、巡回の地点を作り直す（始めの位置と、その 5 m 前）
void restart_robot( EntityObject& object, RobotBehaviorComponent& robot )
{
	robot.mode = RobotBehaviorComponent::Mode::STAND;
	robot.timer = 0.f;
	robot.look = RobotBehaviorComponent::Look::NORMAL;
	robot.is_shutdown_requested = false;

	object.play_animation( "Stand", false, true );

	if ( auto* patrol = object.get_entity()->get_component< PatrolComponent >() )
	{
		patrol->current = 0;
		patrol->waypoints = { object.get_location(), object.get_location() + ( object.get_front() * RobotBehaviorComponent::PatrolForwardDistance ) };
	}
}

/// プレイヤー : 状態を戻し、回らない・摩擦 0・質量 50 にする
void restart_player( EntityObject& object, PlayerBehaviorComponent& )
{
	PlayerObject( object.get_entity() ).restart();
}

/// 持ち物 : 空にし、望遠鏡を 1 つ持つ
void restart_inventory( EntityObject& object, PlayerInventoryComponent& )
{
	PlayerInventoryObject( object.get_entity() ).restart();
}

/// やり直しの決まり（上から順に行う）
constexpr void ( *RESTART_RULES[] )( EntityObject& ) =
{
	apply< PickupComponent, restart_pickup >,
	apply< ThrowableComponent, restart_throwable >,
	apply< SwitchComponent, restart_switch >,
	apply< ContactCacheComponent, restart_contact_cache >,
	apply< BalloonHoldComponent, restart_balloon >,
	apply< FlickerComponent, restart_flicker >,
	apply< GirlComponent, restart_girl >,
	apply< RobotBehaviorComponent, restart_robot >,
	apply< PlayerBehaviorComponent, restart_player >,
	apply< PlayerInventoryComponent, restart_inventory >,
};

} // namespace

void restart( core::ecs::Entity& entity )
{
	EntityObject object( & entity );
	object.reset_to_start();

	for ( const auto rule : RESTART_RULES )
	{
		rule( object );
	}
}

void kill( core::ecs::Entity& entity )
{
	// プレイヤーは消えない。音を止めて鳴らし、倒れる
	if ( entity.get_component< PlayerBehaviorComponent >() )
	{
		PlayerObject( & entity ).kill();
		return;
	}

	EntityObject object( & entity );
	object.disable();

	// 風船は、割れた後に何かへ影響しない所へ退く
	if ( entity.get_component< BalloonHoldComponent >() && object.is_valid() )
	{
		object.set_location( core::Vector( 0.f, -100.f, 0.f ) );
	}
}

void arrive_at_target( core::ecs::Entity& entity )
{
	if ( auto* girl = entity.get_component< GirlComponent >() )
	{
		EntityObject object( & entity );
		object.set_velocity( core::Vector::Zero );
		girl->float_base_location = object.get_location();
	}
}

} // namespace blue_sky::ecs::object_rules
