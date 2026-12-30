#pragma once

// ChaseScene の実装（ChaseScene*.cpp）だけが使う、小さな道具

#include <blue_sky/chase/ChaseStageLayout.h>

#include <core/ecs/component/CameraComponent.h>
#include <core/ecs/component/ModelComponent.h>
#include <core/ecs/component/RenderComponent.h>
#include <core/ecs/component/ShadowCasterComponent.h>
#include <core/ecs/component/RigidBodyComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/ecs/Entity.h>
#include <core/math/Quaternion.h>

namespace blue_sky
{

using core::ecs::CameraComponent;
using core::ecs::EntityId;
using core::ecs::ModelComponent;
using core::ecs::RenderComponent;
using core::ecs::ShadowCasterComponent;
using core::ecs::RigidBodyComponent;
using core::ecs::TransformComponent;
using core::math::Vector;
using core::physics::RigidBodyShapeType;

constexpr bool  uses_jet = false;				///< ジェットを使うか（最終的に入れるか未定なので、いったん切っている。true で戻る）
constexpr float jump_impulse = 70.f * 3.43f;	///< 跳ぶ力 : 体重 70kg で 0.6m（chase_stage::jump_height）
inline const Vector underground( 0.f, -1000.f, 0.f );	///< 使わないときに置いておく所

inline Vector to_vector( const chase_stage::Point& p ) { return Vector( p.x, p.y, p.z ); }

inline EntityId get_id( const core::ecs::Entity* entity ) { return static_cast< EntityId >( entity->get_id() ); }

inline TransformComponent* add_transform( core::ecs::Entity* entity, const Vector& position )
{
	auto* t = entity->add_component< TransformComponent >();
	t->transform.set_identity();
	t->transform.set_position( position );
	return t;
}

/// 動かない箱の当たり
inline void add_static_body( core::ecs::Entity* entity, const Vector& half, const Vector& offset )
{
	auto* rb = entity->add_component< RigidBodyComponent >();
	rb->shape_type = RigidBodyShapeType::Box;
	rb->shape_size = half;
	rb->offset = offset;
	rb->mass = 0.f;
}

} // namespace blue_sky
