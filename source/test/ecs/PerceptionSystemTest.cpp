#include "pch.h"

#include <core/ecs/EntityManager.h>
#include <core/ecs/component/RigidBodyComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/ecs/system/PhysicsSystem.h>
#include <core/physics/PhysicsManager.h>

#include <blue_sky/ecs/component/PerceivableComponent.h>
#include <blue_sky/ecs/component/PerceptionComponent.h>
#include <blue_sky/ecs/component/AlertComponent.h>
#include <blue_sky/ecs/component/SmokeComponent.h>
#include <blue_sky/ecs/system/AlarmPropagationSystem.h>
#include <blue_sky/ecs/system/PerceptionSystem.h>

// 知覚 System が、視界錐の内側で最も近い対象を見るかを確かめる（物理の世界は nullptr = 遮蔽なし）

namespace
{

using core::ecs::EntityManager;
using core::ecs::TransformComponent;
using blue_sky::ecs::PerceivableComponent;
using blue_sky::ecs::PerceptionComponent;
using blue_sky::ecs::PerceptionSystem;

/// 知覚する敵（原点・既定の向き）を作る
core::ecs::Entity* create_enemy( EntityManager& manager )
{
	auto* e = manager.create_entity();
	e->add_component< TransformComponent >()->transform.set_identity();
	e->add_component< PerceptionComponent >();
	return e;
}

/// 知覚される対象を、敵の目の高さで、敵の前方 forward_distance の所に作る（負なら後ろ）
core::ecs::Entity* create_target( EntityManager& manager, const core::ecs::Entity* enemy, float forward_distance )
{
	const auto& enemy_transform = enemy->get_component< TransformComponent >()->transform;
	const float eye_height = enemy->get_component< PerceptionComponent >()->eye_height;

	auto* e = manager.create_entity();
	auto* t = e->add_component< TransformComponent >();
	t->transform.set_identity();
	t->transform.set_position( enemy_transform.get_position() + enemy_transform.forward() * forward_distance + core::math::Vector( 0.f, eye_height, 0.f ) );
	e->add_component< PerceivableComponent >();
	return e;
}

void setup_systems( EntityManager& manager )
{
	manager.add_system< PerceptionSystem >( 30, nullptr );
}

} // namespace

TEST( PerceptionSystemTest, 視界錐の内側で最も近い対象を見る )
{
	EntityManager manager;
	setup_systems( manager );

	auto* enemy = create_enemy( manager );
	create_target( manager, enemy, 10.f );
	auto* nearest = create_target( manager, enemy, 5.f );
	create_target( manager, enemy, 15.f );
	create_target( manager, enemy, -3.f );	// 後ろ（より近いが見えない）

	manager.update();

	const auto* perception = enemy->get_component< PerceptionComponent >();
	ASSERT_TRUE( perception->target_visible );
	ASSERT_TRUE( perception->has_last_seen );

	const auto expected = nearest->get_component< TransformComponent >()->transform.get_position();
	EXPECT_NEAR( expected.x(), perception->last_seen_position.x(), 1e-4f );
	EXPECT_NEAR( expected.y(), perception->last_seen_position.y(), 1e-4f );
	EXPECT_NEAR( expected.z(), perception->last_seen_position.z(), 1e-4f );
}

TEST( PerceptionSystemTest, 対象が見えなくなれば見えないに戻り_最後に見た位置は残る )
{
	EntityManager manager;
	setup_systems( manager );

	auto* enemy = create_enemy( manager );
	auto* target = create_target( manager, enemy, 5.f );

	manager.update();
	ASSERT_TRUE( enemy->get_component< PerceptionComponent >()->target_visible );

	manager.destroy_entity( target->get_id() );
	create_target( manager, enemy, -5.f );	// 後ろだけ

	manager.update();

	const auto* perception = enemy->get_component< PerceptionComponent >();
	EXPECT_FALSE( perception->target_visible );
	EXPECT_TRUE( perception->has_last_seen );
}

TEST( PerceptionSystemTest, 対象がいなければ見えない )
{
	EntityManager manager;
	manager.add_system< PerceptionSystem >( 30, nullptr );

	auto* enemy = create_enemy( manager );
	enemy->get_component< PerceptionComponent >()->target_visible = true;

	manager.update();

	EXPECT_FALSE( enemy->get_component< PerceptionComponent >()->target_visible );
}

TEST( PerceptionSystemTest, 敵が複数でもそれぞれ判定する )
{
	EntityManager manager;
	setup_systems( manager );

	auto* a = create_enemy( manager );
	auto* b = create_enemy( manager );
	create_target( manager, a, 5.f );	// 2 体とも原点・同じ向きなので両方に見える

	manager.update();

	EXPECT_TRUE( a->get_component< PerceptionComponent >()->target_visible );
	EXPECT_TRUE( b->get_component< PerceptionComponent >()->target_visible );
}

TEST( PerceptionSystemTest, 見えにくい対象は_近くでないと見つからない )
{
	EntityManager manager;
	setup_systems( manager );

	auto* enemy = create_enemy( manager );
	auto* perception = enemy->get_component< PerceptionComponent >();
	auto* target = create_target( manager, enemy, perception->cone.view_distance * 0.7f );
	auto* perceivable = target->get_component< PerceivableComponent >();

	manager.update();
	EXPECT_TRUE( perception->target_visible );

	perceivable->visibility = 0.6f;
	manager.update();
	EXPECT_FALSE( perception->target_visible );

	perceivable->visibility = 0.8f;
	manager.update();
	EXPECT_TRUE( perception->target_visible );
}

TEST( PerceptionSystemTest, 足元が見えなくても_上半身が見えれば気づく )
{
	EntityManager manager;
	setup_systems( manager );

	auto* enemy = create_enemy( manager );
	auto* perception = enemy->get_component< PerceptionComponent >();
	auto* target = create_target( manager, enemy, -1.f );	// 足元は見えない所

	manager.update();
	EXPECT_FALSE( perception->target_visible );

	target->get_component< PerceivableComponent >()->body_offset = enemy->get_component< TransformComponent >()->transform.forward() * 6.f;
	manager.update();
	EXPECT_TRUE( perception->target_visible );
	EXPECT_NEAR( target->get_component< TransformComponent >()->transform.get_position().z(), perception->last_seen_position.z(), 1e-4f );	// 追う先は足元
}

TEST( PerceptionSystemTest, 体を寄せた薄い壁の裏では見つからず_壁が無ければ見つかる )
{
	using namespace core::ecs;
	using core::math::Vector;

	for ( const float gap : { 0.32f, 0.4f, 0.55f } )
	{
		core::physics::PhysicsManager physics;
		EntityManager manager;
		manager.add_system< PhysicsSystem >( 10, & physics );
		manager.add_system< PerceptionSystem >( 30, & physics );

		auto add_box = [&] ( const Vector& center, const Vector& half )
		{
			auto* e = manager.create_entity();
			auto* t = e->add_component< TransformComponent >();
			t->transform.set_identity();
			t->transform.set_position( center );
			auto* rb = e->add_component< RigidBodyComponent >();
			rb->shape_type = core::physics::RigidBodyShapeType::Box;
			rb->shape_size = half;
			rb->mass = 0.f;
			return e;
		};
		add_box( Vector( 0.f, -1.f, 0.f ), Vector( 20.f, 1.f, 20.f ) );    // 床

		auto* enemy = create_enemy( manager );
		auto* perception = enemy->get_component< PerceptionComponent >();
		const Vector forward = enemy->get_component< TransformComponent >()->transform.forward();

		// 人 : 敵の 6m 前。剛体（カプセル）を持つ
		auto* player = manager.create_entity();
		auto* t = player->add_component< TransformComponent >();
		t->transform.set_identity();
		t->transform.set_position( forward * 6.f );
		auto* rb = player->add_component< RigidBodyComponent >();
		rb->shape_type = core::physics::RigidBodyShapeType::Capsule;
		rb->shape_size = Vector( 0.3f, 1.f, 0.f );
		rb->offset = Vector( 0.f, 0.8f, 0.f );
		rb->mass = 0.f;
		auto* perceivable = player->add_component< PerceivableComponent >();
		perceivable->body_offset = Vector( 0.f, 1.3f, 0.f );
		perceivable->is_traced_to_end = true;

		// 厚さ 4cm の板が、人の gap だけ手前にある
		auto* wall = add_box( forward * ( 6.f - gap ) + Vector( 0.f, 1.f, 0.f ), Vector( 1.f, 1.f, 0.02f ) );
		manager.update();
		manager.update();
		EXPECT_FALSE( perception->target_visible ) << "すき間 " << gap;

		manager.destroy_entity( wall->get_id() );
		manager.update();
		manager.update();
		EXPECT_TRUE( perception->target_visible ) << "すき間 " << gap;
	}
}

TEST( PerceptionSystemTest, 間に煙があると見えず_隠れている対象も見えない )
{
	EntityManager manager;
	setup_systems( manager );

	auto* enemy = create_enemy( manager );
	auto* perception = enemy->get_component< PerceptionComponent >();
	auto* target = create_target( manager, enemy, 6.f );
	manager.update();
	EXPECT_TRUE( perception->target_visible );

	auto* smoke = create_target( manager, enemy, 3.f );
	smoke->remove_component< PerceivableComponent >();
	smoke->add_component< blue_sky::ecs::SmokeComponent >()->radius = 1.f;
	manager.update();
	EXPECT_FALSE( perception->target_visible );

	manager.destroy_entity( smoke->get_id() );
	manager.update();
	EXPECT_TRUE( perception->target_visible );

	target->get_component< PerceivableComponent >()->is_hidden = true;
	manager.update();
	EXPECT_FALSE( perception->target_visible );
}

TEST( AlarmPropagationSystemTest, 警報中の敵が半径の内側の敵だけに伝え_半径が0なら伝えない )
{
	using blue_sky::ecs::AlertComponent;
	EntityManager manager;
	manager.add_system< blue_sky::ecs::AlarmPropagationSystem >( 45 );
	auto add = [&] ( float x )
	{
		auto* e = create_enemy( manager );
		e->get_component< TransformComponent >()->transform.set_position( core::math::Vector( x, 0.f, 0.f ) );
		return e->add_component< AlertComponent >();
	};
	auto* source = add( 0.f );
	auto* near_one = add( 5.f );
	auto* far_one = add( 20.f );
	source->state = blue_sky::ai::AlertState::Alarmed;

	source->alarm_radius = 0.f;
	manager.update();
	EXPECT_EQ( near_one->awareness, 0.f );

	source->alarm_radius = 14.f;
	manager.update();
	EXPECT_GT( near_one->awareness, 0.f );
	EXPECT_EQ( far_one->awareness, 0.f );
}
