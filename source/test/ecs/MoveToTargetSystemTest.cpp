#include "pch.h"

#include "ManualContext.h"

#include <blue_sky/ObjectFactory.h>
#include <blue_sky/ecs/EntityObject.h>
#include <blue_sky/ecs/MoveToTarget.h>
#include <blue_sky/ecs/system/MoveToTargetSystem.h>
#include <blue_sky/ecs/component/TargetMoverComponent.h>
#include <blue_sky/ecs/component/TargetLocationComponent.h>
#include <blue_sky/ecs/component/TargetDirectionComponent.h>

#include <core/ecs/component/TransformComponent.h>
#include <core/physics/PhysicsManager.h>

#include <vector>

// 目標の設定はコンポーネントの付け外しだけで行い、動かすのは MoveToTargetSystem。
// 以前は動かす窓口（TargetMover）の偽物で確かめていた。窓口は無くしたので、本物の物体（位置・剛体・向き）で確かめる

using blue_sky::ecs::EntityObject;
using blue_sky::ecs::MoveToTargetSystem;
using blue_sky::ecs::TargetMoverComponent;
using blue_sky::ecs::TargetLocationComponent;
using blue_sky::ecs::TargetDirectionComponent;
using core::Vector;
using core::ecs::EntityId;
namespace move_to_target = blue_sky::ecs::move_to_target;

namespace
{

/// 重力の無い、物理で動く物体（少女）を原点に作る
struct Fixture
{
	core::physics::PhysicsManager physics;
	core::ecs::EntityManager manager;
	ManualContext context{ & physics };
	blue_sky::ObjectFactory factory{ & manager, & physics, nullptr, & context };

	~Fixture()
	{
		factory.clear();
		manager.clear();
	}

	EntityId create() { return * factory.create_object( "girl" ); }
	core::ecs::Entity* entity( EntityId id ) { return manager.find( id ); }
	EntityObject object( EntityId id ) { return EntityObject( manager.find( id ) ); }
	MoveToTargetSystem* system() { return manager.get_system< MoveToTargetSystem >(); }

	bool has_location( EntityId id ) { return entity( id )->get_component< TargetLocationComponent >() != nullptr; }
	bool has_direction( EntityId id ) { return entity( id )->get_component< TargetDirectionComponent >() != nullptr; }

	/// 1 フレーム（1/60 秒）進める
	void update() { context.run( manager, phase::MOVE_TO_TARGET, 1.f / 60.f ); }
};

void expect_near( const Vector& a, const Vector& b )
{
	EXPECT_NEAR( a.x(), b.x(), 0.0001f );
	EXPECT_NEAR( a.y(), b.y(), 0.0001f );
	EXPECT_NEAR( a.z(), b.z(), 0.0001f );
}

} // namespace

// ---- 着いたかの判定（以前は ActiveObjectManager::is_target_location_reached） ----

TEST( MoveToTargetSystemTest, 残りが_0_1_未満なら着いたことにする )
{
	EXPECT_TRUE( move_to_target::is_location_reached( 0.05f, 1.f, 1.f / 60.f ) );
	EXPECT_FALSE( move_to_target::is_location_reached( 0.5f, 1.f, 1.f / 60.f ) );
}

TEST( MoveToTargetSystemTest, このフレームで進める距離以内なら着いたことにする )
{
	// 速さ 30 で 1/30 秒のフレームなら 1 進む。以前は 0.1 未満に入るまで目標の周りを行ったり来たりしていた
	EXPECT_TRUE( move_to_target::is_location_reached( 0.8f, 30.f, 1.f / 30.f ) );
	EXPECT_FALSE( move_to_target::is_location_reached( 1.2f, 30.f, 1.f / 30.f ) );
}

TEST( MoveToTargetSystemTest, 経過時間が_0_でも_0_1_の判定は効く )
{
	EXPECT_TRUE( move_to_target::is_location_reached( 0.09f, 10.f, 0.f ) );
	EXPECT_FALSE( move_to_target::is_location_reached( 0.2f, 10.f, 0.f ) );
}

// ---- 目標地点 ----

TEST( MoveToTargetSystemTest, 頼んだだけでは動かず_着くまでは毎フレーム目標へ速度を向ける )
{
	Fixture f;
	const auto id = f.create();

	ASSERT_TRUE( move_to_target::set_location( f.entity( id ), Vector( 10.f, 0.f, 0.f ), 2.f ) );
	expect_near( f.object( id ).get_velocity(), Vector::Zero );

	f.update();
	expect_near( f.object( id ).get_velocity(), Vector( 2.f, 0.f, 0.f ) );

	// 途中で別の向きへ押されても、次のフレームで向け直す
	f.object( id ).set_velocity( Vector( 0.f, 0.f, 5.f ) );
	f.update();
	expect_near( f.object( id ).get_velocity(), Vector( 2.f, 0.f, 0.f ) );
	EXPECT_TRUE( f.has_location( id ) );
}

TEST( MoveToTargetSystemTest, 着いたら目標地点に置いて止め_目標を外し_次からは何もしない )
{
	Fixture f;
	const auto id = f.create();

	ASSERT_TRUE( move_to_target::set_location( f.entity( id ), Vector( 10.f, 0.f, 0.f ), 2.f ) );

	f.object( id ).set_location( Vector( 9.95f, 0.f, 0.f ) );		// 残り 0.05（0.1 未満）
	f.object( id ).set_velocity( Vector( 2.f, 0.f, 0.f ) );
	f.update();

	expect_near( f.object( id ).get_location(), Vector( 10.f, 0.f, 0.f ) );
	expect_near( f.object( id ).get_velocity(), Vector::Zero );
	EXPECT_FALSE( f.has_location( id ) );

	f.object( id ).set_velocity( Vector( 0.f, 0.f, 3.f ) );
	f.update();
	expect_near( f.object( id ).get_velocity(), Vector( 0.f, 0.f, 3.f ) );
}

TEST( MoveToTargetSystemTest, 目標地点を設定し直すと置き換わる )
{
	Fixture f;
	const auto id = f.create();

	ASSERT_TRUE( move_to_target::set_location( f.entity( id ), Vector( 10.f, 0.f, 0.f ), 2.f ) );
	ASSERT_TRUE( move_to_target::set_location( f.entity( id ), Vector( 0.f, 5.f, 0.f ), 3.f ) );
	f.update();

	expect_near( f.object( id ).get_velocity(), Vector( 0.f, 3.f, 0.f ) );
}

TEST( MoveToTargetSystemTest, 着いた後で設定した新しい目標へ動く )
{
	Fixture f;
	const auto id = f.create();

	ASSERT_TRUE( move_to_target::set_location( f.entity( id ), Vector::Zero, 1.f ) );		// 今いる所 → すぐ着く
	f.update();
	ASSERT_FALSE( f.has_location( id ) );

	ASSERT_TRUE( move_to_target::set_location( f.entity( id ), Vector( 0.f, 0.f, 20.f ), 1.f ) );
	f.update();
	expect_near( f.object( id ).get_velocity(), Vector( 0.f, 0.f, 1.f ) );
}

TEST( MoveToTargetSystemTest, 同じフレームに何個着いても_消したり印を付け直したりしても_全部が着く )
{
	Fixture f;
	std::vector< EntityId > ids;

	for ( int n = 0; n < 5; n++ ) { ids.push_back( f.create() ); }

	f.manager.destroy_entity( ids[ 1 ] );								// 消す
	f.entity( ids[ 3 ] )->remove_component< TargetMoverComponent >();	// 外して付け直す（番号は元のまま）
	f.entity( ids[ 3 ] )->add_component< TargetMoverComponent >();
	ids.push_back( f.create() );										// 後から作る

	for ( int n = 5; n >= 0; n-- )
	{
		EXPECT_EQ( move_to_target::set_location( f.entity( ids[ n ] ), Vector( 0.f, 0.05f, 0.f ), 1.f ), n != 1 );	// 消した物体には設定できない
	}

	EXPECT_EQ( f.system()->debug_target_count(), 5u );
	f.update();
	EXPECT_EQ( f.system()->debug_target_count(), 0u );

	for ( const int n : { 0, 2, 3, 4, 5 } )
	{
		expect_near( f.object( ids[ n ] ).get_location(), Vector( 0.f, 0.05f, 0.f ) );
	}
}

TEST( MoveToTargetSystemTest, 目標を持ったまま消した_Entity_は回さない )
{
	Fixture f;
	const auto id = f.create();
	const auto other = f.create();

	ASSERT_TRUE( move_to_target::set_location( f.entity( id ), Vector( 10.f, 0.f, 0.f ), 1.f ) );
	ASSERT_TRUE( move_to_target::set_location( f.entity( other ), Vector( 10.f, 0.f, 0.f ), 1.f ) );

	f.manager.destroy_entity( id );
	EXPECT_EQ( f.system()->debug_target_count(), 1u );

	f.update();
	expect_near( f.object( other ).get_velocity(), Vector( 1.f, 0.f, 0.f ) );
}

// ---- 毎フレーム回すのは目標を持つ物体だけ ----

TEST( MoveToTargetSystemTest, 目標を持たない物体は回さない )
{
	Fixture f;
	std::vector< EntityId > ids;

	for ( int n = 0; n < 5; n++ ) { ids.push_back( f.create() ); }

	EXPECT_EQ( f.system()->debug_target_count(), 0u );

	ASSERT_TRUE( move_to_target::set_location( f.entity( ids[ 3 ] ), Vector( 10.f, 0.f, 0.f ), 1.f ) );
	ASSERT_TRUE( move_to_target::set_direction( f.entity( ids[ 1 ] ), 90.f, 1.f ) );
	EXPECT_EQ( f.system()->debug_target_count(), 2u );

	f.update();
	expect_near( f.object( ids[ 3 ] ).get_velocity(), Vector( 1.f, 0.f, 0.f ) );
	EXPECT_FLOAT_EQ( f.object( ids[ 1 ] ).get_direction_degree(), 1.f );
	expect_near( f.object( ids[ 0 ] ).get_velocity(), Vector::Zero );
}

TEST( MoveToTargetSystemTest, 着いて目標が無くなったら回す一覧から外れる_向きが残れば残る )
{
	Fixture f;
	const auto id = f.create();
	const auto other = f.create();

	// 地点だけ : 着いたら外れる。地点と向き : 着いても向きが残るので外れない
	ASSERT_TRUE( move_to_target::set_location( f.entity( id ), Vector::Zero, 1.f ) );
	ASSERT_TRUE( move_to_target::set_location( f.entity( other ), Vector::Zero, 1.f ) );
	ASSERT_TRUE( move_to_target::set_direction( f.entity( other ), 90.f, 1.f ) );
	EXPECT_EQ( f.system()->debug_target_count(), 2u );

	f.update();
	EXPECT_FALSE( f.has_location( id ) );
	EXPECT_FALSE( f.has_location( other ) );
	EXPECT_EQ( f.system()->debug_target_count(), 1u );

	f.update();
	EXPECT_FLOAT_EQ( f.object( other ).get_direction_degree(), 2.f );

	move_to_target::clear_all( f.manager );
	EXPECT_EQ( f.system()->debug_target_count(), 0u );
}

TEST( MoveToTargetSystemTest, 目標を先に付けてから印を付けても回す )
{
	Fixture f;
	const auto id = f.create();
	auto* entity = f.entity( id );
	entity->remove_component< TargetMoverComponent >();

	auto* target = entity->add_component< TargetLocationComponent >();
	target->location = Vector( 10.f, 0.f, 0.f );
	target->speed = 1.f;
	EXPECT_EQ( f.system()->debug_target_count(), 0u );		// 印が無いうちは対象ではない

	entity->add_component< TargetMoverComponent >();
	EXPECT_EQ( f.system()->debug_target_count(), 1u );

	f.update();
	expect_near( f.object( id ).get_velocity(), Vector( 1.f, 0.f, 0.f ) );

	entity->remove_component< TargetMoverComponent >();
	EXPECT_EQ( f.system()->debug_target_count(), 0u );
}

TEST( MoveToTargetSystemTest, 印の無い_Entity_には目標を設定できず_位置の無い物体は動かさない )
{
	Fixture f;
	f.create();		// System を足す

	auto* entity = f.manager.create_entity();
	EXPECT_FALSE( move_to_target::set_location( entity, Vector::Zero, 1.f ) );
	EXPECT_FALSE( move_to_target::set_direction( entity, 90.f, 1.f ) );
	EXPECT_FALSE( move_to_target::set_direction_to_entity( entity, entity->get_id(), 1.f ) );

	entity->add_component< TargetMoverComponent >();
	EXPECT_TRUE( move_to_target::set_location( entity, Vector::Zero, 1.f ) );
	f.update();		// 落ちない
	EXPECT_NE( entity->get_component< TargetLocationComponent >(), nullptr );
}

// ---- 目標の向き ----

TEST( MoveToTargetSystemTest, 決まった向きは着いても外さず追い続ける )
{
	Fixture f;
	const auto id = f.create();

	ASSERT_TRUE( move_to_target::set_direction( f.entity( id ), 90.f, 60.f ) );

	f.update();
	EXPECT_FLOAT_EQ( f.object( id ).get_direction_degree(), 60.f );
	f.update();
	EXPECT_FLOAT_EQ( f.object( id ).get_direction_degree(), 90.f );
	f.object( id ).set_direction_degree( 80.f );
	f.update();
	EXPECT_FLOAT_EQ( f.object( id ).get_direction_degree(), 90.f );
}

TEST( MoveToTargetSystemTest, 物体の方向を追わせると決まった向きはやめる_逆も同じ )
{
	Fixture f;
	const auto id = f.create();
	const auto target = f.create();
	f.object( target ).set_location( Vector( 0.f, 0.f, -4.f ) );		// 真後ろ（180 度）

	ASSERT_TRUE( move_to_target::set_direction( f.entity( id ), 90.f, 360.f ) );
	ASSERT_TRUE( move_to_target::set_direction_to_entity( f.entity( id ), target, 360.f ) );
	f.update();
	EXPECT_NEAR( f.object( id ).get_direction_degree(), 180.f, 0.001f );

	ASSERT_TRUE( move_to_target::set_direction( f.entity( id ), 45.f, 360.f ) );
	f.update();
	EXPECT_NEAR( f.object( id ).get_direction_degree(), 45.f, 0.001f );
}

TEST( MoveToTargetSystemTest, 向く先の物体が消えたら目標の向きを捨てる )
{
	Fixture f;
	const auto id = f.create();
	const auto target = f.create();

	ASSERT_TRUE( move_to_target::set_direction_to_entity( f.entity( id ), target, 1.f ) );
	f.manager.destroy_entity( target );
	f.update();

	EXPECT_FALSE( f.has_direction( id ) );
}

TEST( MoveToTargetSystemTest, やり直すと全部の目標を捨てる )
{
	Fixture f;
	const auto id = f.create();

	ASSERT_TRUE( move_to_target::set_location( f.entity( id ), Vector( 10.f, 0.f, 0.f ), 1.f ) );
	ASSERT_TRUE( move_to_target::set_direction( f.entity( id ), 90.f, 1.f ) );

	move_to_target::clear_all( f.manager );
	f.update();

	EXPECT_FALSE( f.has_location( id ) );
	EXPECT_FALSE( f.has_direction( id ) );
	expect_near( f.object( id ).get_velocity(), Vector::Zero );
	EXPECT_FLOAT_EQ( f.object( id ).get_direction_degree(), 0.f );
}
