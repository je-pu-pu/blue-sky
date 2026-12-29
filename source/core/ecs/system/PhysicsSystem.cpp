#include "PhysicsSystem.h"
#include <core/TimeManager.h>
#include <core/physics/PhysicsManager.h>
#include <core/math/Quaternion.h>

#include <algorithm>

namespace core::ecs
{

using PhysicsManager = core::physics::PhysicsManager;
using RigidBodyCreateInfo = core::physics::RigidBodyCreateInfo;
using Quaternion = core::math::Quaternion;
using Vector = core::math::Vector;

void PhysicsSystem::initialize_rigid_body( EntityId id, RigidBodyComponent* rigid_body, TransformComponent* transform )
{
	if ( rigid_body->handle.is_valid() )
	{
		return;
	}

	auto* physics_manager = physics_manager_;

	if ( ! physics_manager )
	{
		return;
	}

	// 生成パラメータを設定
	RigidBodyCreateInfo info;
	info.shape_type = rigid_body->shape_type;
	info.shape_size = rigid_body->shape_size;
	info.mass = rigid_body->mass;
	info.collision_group = rigid_body->collision_group;
	info.collision_mask = rigid_body->collision_mask;

	// offset を適用した transform を設定
	info.transform = transform->transform;
	Vector rotated_offset = Vector::transform( rigid_body->offset, transform->transform.get_rotation() );
	info.transform.get_position() += rotated_offset;

	// 剛体を生成
	rigid_body->handle = physics_manager->create_rigid_body( info );

	// 角速度係数と摩擦係数を設定
	if ( rigid_body->handle.is_valid() )
	{
		physics_manager->set_rigid_body_angular_factor( rigid_body->handle, rigid_body->angular_factor );
		rigid_body->handle.set_friction( rigid_body->friction );

		// userPointer に Entity の番号のタグを付ける（以前は RigidBodyComponent* を入れ、当たりで読む側がキャストしていた）
		rigid_body->handle.set_entity_tag( id );
	}
}

PhysicsSystem::~PhysicsSystem()
{
	for ( auto& pair : get_component_list() )
	{
		release_rigid_body( std::get< RigidBodyComponent* >( pair.second ) );
	}
}

void PhysicsSystem::on_remove_entity( EntityId, ComponentTuple& component_tuple )
{
	release_rigid_body( std::get< RigidBodyComponent* >( component_tuple ) );
}

void PhysicsSystem::release_rigid_body( RigidBodyComponent* rigid_body )
{
	if ( ! rigid_body || ! rigid_body->handle.is_valid() || ! physics_manager_ )
	{
		return;
	}

	physics_manager_->destroy_rigid_body( rigid_body->handle );
}

void PhysicsSystem::step() const
{
	if ( ! time_manager_ )
	{
		physics_manager_->step_simulation();
		return;
	}

	// 1 回で進められる長さ（1/120 秒を 5 回）を超えると、その分の時間が失われるので、分けて進める。読み込みの後などの長い 1 コマは、0.1 秒で打ち切る
	constexpr float longest = 0.1f, part = 1.f / 30.f;
	for ( float rest = ( std::min )( longest, time_manager_->get_delta_time() ); rest > 0.f; rest -= part )
	{
		physics_manager_->step_simulation( ( std::min )( part, rest ) );
	}
}

void PhysicsSystem::update()
{
	auto* physics_manager = physics_manager_;

	if ( ! physics_manager )
	{
		return;
	}

	// 物理シミュレーションのステップを進める
	step();

	// 各 Entity の Component を更新
	for ( auto& pair : get_component_list() )
	{
		auto& component_tuple = pair.second;

		auto* rigid_body = std::get<RigidBodyComponent*>( component_tuple );
		auto* transform = std::get<TransformComponent*>( component_tuple );

		// 未初期化の RigidBody を初期化
		if ( ! rigid_body->handle.is_valid() )
		{
			initialize_rigid_body( pair.first, rigid_body, transform );
		}

		// 物理演算の結果を TransformComponent に反映
		if ( rigid_body->handle.is_valid() )
		{
			Vector position;
			Quaternion rotation;

			physics_manager->get_rigid_body_transform( rigid_body->handle, position, rotation );

			// offset を引いて Entity の位置を算出
			Vector rotated_offset = Vector::transform( rigid_body->offset, rotation );
			transform->transform.set_position( position - rotated_offset );
			transform->transform.set_rotation( rotation );
		}
	}
}

} // namespace core::ecs
