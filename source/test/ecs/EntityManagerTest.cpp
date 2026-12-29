#include "pch.h"

#include <core/ecs/EntityManager.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/ecs/component/RigidBodyComponent.h>
#include <blue_sky/ecs/component/BalloonComponent.h>
#include <core/ecs/component/ParticleSystemComponent.h>
#include <core/ecs/system/ParticleSystem.h>
#include <core/ecs/system/PhysicsSystem.h>

namespace {

/**
 * update() が呼ばれた回数を記録するテスト用 System
 *
 * TransformComponent のみを要求する。
 * EntityManager::update() を呼ぶと、登録済みの Entity 1 つにつき
 * update_count が 1 増える。これにより System への自動登録・解除を検証できる。
 */
class CountSystem : public core::ecs::System< core::ecs::TransformComponent >
{
public:
	mutable int update_count = 0;
	void update() override { for_each( [ this ] ( ComponentTuple& ) { update_count++; } ); }
};

/// 描く System の代わり（描く段階の優先度で足す）
class RenderCountSystem : public core::ecs::System< core::ecs::TransformComponent >
{
public:
	mutable int update_count = 0;
	void update() override { for_each( [ this ] ( ComponentTuple& ) { update_count++; } ); }
};

/**
 * 複数コンポーネントを要求するテスト用 System
 *
 * TransformComponent と RigidBodyComponent の両方が揃った Entity だけが
 * 自動登録される。片方だけでは登録されないことを検証するために使用する。
 */
class DualCountSystem : public core::ecs::System< core::ecs::TransformComponent, core::ecs::RigidBodyComponent >
{
public:
	mutable int update_count = 0;
	void update() override { for_each( [ this ] ( ComponentTuple& ) { update_count++; } ); }
};

} // namespace

// ---------------------------------------------------------------------------
// Entity 基本操作
// ---------------------------------------------------------------------------

/**
 * Entity の生成と Component の追加・取得・削除の基本フローを検証する
 */
TEST( EcsTest, EntityManagerTest )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	auto entity = em->create_entity();
	EXPECT_NE( nullptr, entity );

	// Component を追加し、同じポインタで取得できることを確認
	auto tc = entity->add_component< core::ecs::TransformComponent >();
	EXPECT_NE( nullptr, tc );
	EXPECT_EQ( tc, entity->get_component< core::ecs::TransformComponent >() );

	// 削除後は nullptr が返る
	entity->remove_component< core::ecs::TransformComponent >();
	EXPECT_EQ( nullptr, entity->get_component< core::ecs::TransformComponent >() );

	// 別の型の Component も追加できる
	auto psc = entity->add_component< core::ecs::ParticleSystemComponent >();
	EXPECT_NE( nullptr, psc );
}

/**
 * create_entity() が毎回異なる ID を付与することを検証する
 *
 * EntityManager は内部カウンタ (next_entity_id_) をインクリメントするため、
 * 同一セッション内で ID が重複することはない。
 */
TEST( EcsTest, EntityIdUniqueness )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	auto e1 = em->create_entity();
	auto e2 = em->create_entity();
	auto e3 = em->create_entity();

	EXPECT_NE( e1->get_id(), e2->get_id() );
	EXPECT_NE( e2->get_id(), e3->get_id() );
	EXPECT_NE( e1->get_id(), e3->get_id() );
}

/**
 * destroy_entity() で Entity が破棄されることを検証する
 *
 * 破棄された ID は再利用されず、次に作成される Entity は新しい ID を持つ。
 */
TEST( EcsTest, DestroyEntity )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	auto entity = em->create_entity();
	auto id = entity->get_id();

	entity->add_component< core::ecs::TransformComponent >();
	em->destroy_entity( id );

	// 破棄後に作成した Entity は別の ID を持つ
	auto entity2 = em->create_entity();
	EXPECT_NE( id, entity2->get_id() );
}

/**
 * destroy_entity() で、その Entity が System の対象から外れることを検証する
 *
 * 以前は Entity だけを消していて、System は消えた Entity のコンポーネントを指したまま update していた
 */
TEST( EcsTest, DestroyEntityRemovesFromSystems )
{
	core::ecs::EntityManager entity_manager;
	auto em = & entity_manager;

	em->add_system< CountSystem >();
	em->add_system< DualCountSystem >();

	auto* e = em->create_entity();
	e->add_component< core::ecs::TransformComponent >();
	e->add_component< core::ecs::RigidBodyComponent >();

	EXPECT_EQ( 1u, em->get_system< CountSystem >()->debug_entity_count() );
	EXPECT_EQ( 1u, em->get_system< DualCountSystem >()->debug_entity_count() );

	em->destroy_entity( e->get_id() );	// e はここで無効になる

	EXPECT_EQ( 0u, em->get_system< CountSystem >()->debug_entity_count() );
	EXPECT_EQ( 0u, em->get_system< DualCountSystem >()->debug_entity_count() );

	em->update();
	EXPECT_EQ( 0, em->get_system< CountSystem >()->update_count );
	EXPECT_EQ( 0, em->get_system< DualCountSystem >()->update_count );
}

namespace {

/// 壊された数を数えるコンポーネント（destroy_entity がコンポーネントを外すかを確かめる）
struct CountedComponent : public core::ecs::Component
{
	static int destroyed_count;
	~CountedComponent() override { destroyed_count++; }
};

int CountedComponent::destroyed_count = 0;

} // namespace

/**
 * destroy_entity() で、その Entity のコンポーネントが外れ（壊され）、残った Entity は影響を受けないことを検証する
 */
TEST( EcsTest, DestroyEntityRemovesComponentsAndKeepsOthers )
{
	core::ecs::EntityManager entity_manager;
	auto em = & entity_manager;

	em->add_system< CountSystem >();

	auto* doomed = em->create_entity();
	doomed->add_component< core::ecs::TransformComponent >();
	doomed->add_component< CountedComponent >();

	auto* survivor = em->create_entity();
	auto* survivor_transform = survivor->add_component< core::ecs::TransformComponent >();
	auto* survivor_counted = survivor->add_component< CountedComponent >();

	const auto doomed_id = doomed->get_id();
	CountedComponent::destroyed_count = 0;
	em->destroy_entity( doomed_id );

	// 消した Entity のコンポーネントだけが壊される
	EXPECT_EQ( 1, CountedComponent::destroyed_count );

	// 残った Entity のコンポーネントはそのまま・System の対象のまま
	EXPECT_EQ( survivor_transform, survivor->get_component< core::ecs::TransformComponent >() );
	EXPECT_EQ( survivor_counted, survivor->get_component< CountedComponent >() );
	EXPECT_EQ( 1u, em->get_system< CountSystem >()->debug_entity_count() );

	em->update();
	EXPECT_EQ( 1, em->get_system< CountSystem >()->update_count );

	// 同じ id をもう一度消しても何もしない
	em->destroy_entity( doomed_id );
	EXPECT_EQ( 1, CountedComponent::destroyed_count );
	EXPECT_EQ( 1u, em->get_system< CountSystem >()->debug_entity_count() );
}

/**
 * is_alive() と find() で、EntityId から生きている Entity を引けることを検証する
 *
 * 消した後・作っていない id では false / nullptr。clear の後も古い id は生き返らない（番号を二度と使わない）
 */
TEST( EcsTest, IsAliveAndFind )
{
	core::ecs::EntityManager entity_manager;
	auto em = & entity_manager;

	auto* e1 = em->create_entity();
	auto* e2 = em->create_entity();
	const auto id1 = e1->get_id();
	const auto id2 = e2->get_id();

	EXPECT_TRUE( em->is_alive( id1 ) );
	EXPECT_EQ( e1, em->find( id1 ) );
	EXPECT_EQ( e2, em->find( id2 ) );

	// 作っていない id
	EXPECT_FALSE( em->is_alive( id2 + 100 ) );
	EXPECT_EQ( nullptr, em->find( id2 + 100 ) );

	// 消した後
	em->destroy_entity( id1 );
	EXPECT_FALSE( em->is_alive( id1 ) );
	EXPECT_EQ( nullptr, em->find( id1 ) );
	EXPECT_TRUE( em->is_alive( id2 ) );
	EXPECT_EQ( e2, em->find( id2 ) );

	// const からも引ける
	const auto& const_em = entity_manager;
	EXPECT_EQ( e2, const_em.find( id2 ) );

	// clear の後、新しい Entity が古い id を使うことは無い
	em->clear();
	EXPECT_FALSE( em->is_alive( id2 ) );
	auto* e3 = em->create_entity();
	EXPECT_NE( id1, e3->get_id() );
	EXPECT_NE( id2, e3->get_id() );
	EXPECT_FALSE( em->is_alive( id1 ) );
	EXPECT_FALSE( em->is_alive( id2 ) );
	EXPECT_EQ( e3, em->find( e3->get_id() ) );
}

// ---------------------------------------------------------------------------
// Component 操作
// ---------------------------------------------------------------------------

/**
 * 同じ型の Component を同一 Entity に二重追加すると nullptr が返ることを検証する
 *
 * EntityManager::add_component() は、既に同じ型が登録済みの場合に nullptr を返す。
 * 最初に追加したインスタンスはそのまま有効。
 */
TEST( EcsTest, DuplicateComponentReturnsNull )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	auto entity = em->create_entity();
	auto first = entity->add_component< core::ecs::TransformComponent >();
	EXPECT_NE( nullptr, first );

	auto second = entity->add_component< core::ecs::TransformComponent >();
	EXPECT_EQ( nullptr, second );

	EXPECT_EQ( first, entity->get_component< core::ecs::TransformComponent >() );
}

/**
 * 追加していない型の Component を取得すると nullptr が返ることを検証する
 */
TEST( EcsTest, GetNonExistentComponent )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	auto entity = em->create_entity();
	EXPECT_EQ( nullptr, entity->get_component< core::ecs::TransformComponent >() );
}

/**
 * 1 つの Entity に複数の型の Component を同時に保持できることを検証する
 *
 * また、1 つの Component を削除しても他の Component には影響しないことを確認する。
 */
TEST( EcsTest, MultipleComponentTypes )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	auto entity = em->create_entity();
	auto tc = entity->add_component< core::ecs::TransformComponent >();
	auto rb = entity->add_component< core::ecs::RigidBodyComponent >();
	auto bc = entity->add_component< blue_sky::ecs::BalloonComponent >();

	EXPECT_NE( nullptr, tc );
	EXPECT_NE( nullptr, rb );
	EXPECT_NE( nullptr, bc );

	EXPECT_EQ( tc, entity->get_component< core::ecs::TransformComponent >() );
	EXPECT_EQ( rb, entity->get_component< core::ecs::RigidBodyComponent >() );
	EXPECT_EQ( bc, entity->get_component< blue_sky::ecs::BalloonComponent >() );

	// RigidBodyComponent だけ削除 → 他は残る
	entity->remove_component< core::ecs::RigidBodyComponent >();
	EXPECT_EQ( nullptr, entity->get_component< core::ecs::RigidBodyComponent >() );
	EXPECT_EQ( tc, entity->get_component< core::ecs::TransformComponent >() );
	EXPECT_EQ( bc, entity->get_component< blue_sky::ecs::BalloonComponent >() );
}

// ---------------------------------------------------------------------------
// System 管理
// ---------------------------------------------------------------------------

/**
 * 実在する D3D11 非依存の System (ParticleSystem, PhysicsSystem) を
 * 追加・削除できることを検証する
 */
TEST( EcsTest, SystemTest )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	em->add_system< core::ecs::ParticleSystem >();
	em->add_system< core::ecs::PhysicsSystem >( 0, nullptr );	// update を呼ばないので物理は渡さない

	auto entity = em->create_entity();
	EXPECT_NE( nullptr, entity );

	em->remove_system< core::ecs::ParticleSystem >();
	em->remove_system< core::ecs::PhysicsSystem >();
}

/**
 * get_system() で System のポインタを取得できることを検証する
 *
 * 未追加の場合は nullptr、追加後は有効なポインタ、削除後は再び nullptr。
 */
TEST( EcsTest, GetSystem )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	EXPECT_EQ( nullptr, em->get_system< CountSystem >() );

	em->add_system< CountSystem >();
	EXPECT_NE( nullptr, em->get_system< CountSystem >() );

	em->remove_system< CountSystem >();
	EXPECT_EQ( nullptr, em->get_system< CountSystem >() );
}

/**
 * 同じ型の System を二重追加しても無視されることを検証する
 *
 * EntityManager::add_system() は system_map_ に既に同じ型が存在する場合、
 * 何もせずに return する。ポインタが変わらないことで確認。
 */
TEST( EcsTest, DuplicateAddSystemIsNoop )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	em->add_system< CountSystem >();
	auto* first = em->get_system< CountSystem >();

	em->add_system< CountSystem >();
	EXPECT_EQ( first, em->get_system< CountSystem >() );

	em->remove_system< CountSystem >();
}

// ---------------------------------------------------------------------------
// System と Component の自動登録
//
// ECS の核心機能。Entity に Component を追加すると、その Component を
// 要求する System に Entity が自動登録され、update() の対象になる。
// ---------------------------------------------------------------------------

/**
 * Entity に Component を追加すると、対応する System に自動登録されることを検証する
 *
 * CountSystem は TransformComponent を要求する。
 * TransformComponent を持つ Entity を作成して update() を呼ぶと、
 * CountSystem が対象 1 つぶん数える（update_count が 1 増える）。
 */
TEST( EcsTest, AutoRegistration )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	em->add_system< CountSystem >();

	auto entity = em->create_entity();
	entity->add_component< core::ecs::TransformComponent >();

	auto* system = em->get_system< CountSystem >();
	system->update_count = 0;

	em->update();
	EXPECT_EQ( 1, system->update_count );

	em->remove_system< CountSystem >();
}

/**
 * 複数の Entity がそれぞれ独立して System に登録されることを検証する
 *
 * 3 つの Entity に TransformComponent を追加すると、
 * update() で CountSystem が 3 回呼ばれる。
 */
TEST( EcsTest, AutoRegistrationMultipleEntities )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	em->add_system< CountSystem >();

	auto e1 = em->create_entity();
	auto e2 = em->create_entity();
	auto e3 = em->create_entity();

	e1->add_component< core::ecs::TransformComponent >();
	e2->add_component< core::ecs::TransformComponent >();
	e3->add_component< core::ecs::TransformComponent >();

	auto* system = em->get_system< CountSystem >();
	system->update_count = 0;

	em->update();
	EXPECT_EQ( 3, system->update_count );

	em->remove_system< CountSystem >();
}

/**
 * 複数コンポーネントを要求する System は、全てが揃うまで登録されないことを検証する
 *
 * DualCountSystem は TransformComponent + RigidBodyComponent の両方を要求する。
 * TransformComponent だけの状態では update_count は 0 のまま。
 * RigidBodyComponent を追加して全コンポーネントが揃うと 1 になる。
 */
TEST( EcsTest, AutoRegistrationRequiresAllComponents )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	em->add_system< DualCountSystem >();

	auto entity = em->create_entity();
	auto* system = em->get_system< DualCountSystem >();

	// 片方だけ → 未登録
	entity->add_component< core::ecs::TransformComponent >();
	system->update_count = 0;
	em->update();
	EXPECT_EQ( 0, system->update_count );

	// 両方揃う → 自動登録
	entity->add_component< core::ecs::RigidBodyComponent >();
	system->update_count = 0;
	em->update();
	EXPECT_EQ( 1, system->update_count );

	em->remove_system< DualCountSystem >();
}

/**
 * Component を削除すると System から自動的に登録解除されることを検証する
 *
 * remove_component() は全 System に on_remove_component() を通知し、
 * System は該当 Entity を component_list_ から削除する。
 */
TEST( EcsTest, RemoveComponentUnregistersFromSystem )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	em->add_system< CountSystem >();

	auto entity = em->create_entity();
	entity->add_component< core::ecs::TransformComponent >();

	auto* system = em->get_system< CountSystem >();
	system->update_count = 0;
	em->update();
	EXPECT_EQ( 1, system->update_count );

	// Component を削除 → System から登録解除、update() が呼ばれなくなる
	entity->remove_component< core::ecs::TransformComponent >();
	system->update_count = 0;
	em->update();
	EXPECT_EQ( 0, system->update_count );

	em->remove_system< CountSystem >();
}

/**
 * Entity + Component が先に存在する状態で System を後から追加した場合にも
 * 既存 Entity が自動登録されることを検証する
 *
 * add_system() は追加時に全 Entity を走査し、
 * 必要な Component が揃っている Entity を component_list_ に登録する。
 */
TEST( EcsTest, LateSystemRegistration )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	// Entity + Component を先に作成
	auto entity = em->create_entity();
	entity->add_component< core::ecs::TransformComponent >();

	// System を後から追加
	em->add_system< CountSystem >();

	auto* system = em->get_system< CountSystem >();
	system->update_count = 0;
	em->update();
	EXPECT_EQ( 1, system->update_count );

	em->remove_system< CountSystem >();
}

// ---------------------------------------------------------------------------
// EntityManager::clear
// ---------------------------------------------------------------------------

/**
 * clear() で全 Entity, Component, System が破棄されることを検証する
 *
 * clear() 後は get_system() が nullptr を返し、
 * 新しい Entity は作成可能（内部 ID カウンタはリセットされない）。
 */
TEST( EcsTest, Clear )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	em->add_system< CountSystem >();

	auto entity = em->create_entity();
	entity->add_component< core::ecs::TransformComponent >();

	em->clear();

	EXPECT_EQ( nullptr, em->get_system< CountSystem >() );

	// clear() 後も新規 Entity を作成可能
	auto entity2 = em->create_entity();
	EXPECT_NE( nullptr, entity2 );
}

// ---------------------------------------------------------------------------
// PhysicsSystem の剛体の解放
//
// 以前は PhysicsManager::destroy_rigid_body を呼ぶ所が無く、Entity を消しても・シーンを替えても
// （EntityManager::clear）剛体が物理の世界に残っていた。
// PhysicsManager は EntityManager より先に作る（後に壊れる）。GameMain も同じ順
// ---------------------------------------------------------------------------

namespace {

/// Transform と RigidBody を持つ Entity を作る（PhysicsSystem の update で剛体ができる）
core::ecs::Entity* create_physics_entity( core::ecs::EntityManager& em )
{
	auto* e = em.create_entity();
	e->add_component< core::ecs::TransformComponent >();
	e->add_component< core::ecs::RigidBodyComponent >();
	return e;
}

} // namespace

/**
 * Entity を消すと、その剛体だけが解放されることを検証する
 */
TEST( EcsTest, DestroyEntityReleasesRigidBody )
{
	core::physics::PhysicsManager physics_manager;
	core::ecs::EntityManager em;
	em.add_system< core::ecs::PhysicsSystem >( 0, & physics_manager );

	auto* e1 = create_physics_entity( em );
	auto* e2 = create_physics_entity( em );
	em.update();
	ASSERT_EQ( 2, physics_manager.get_rigid_body_count() );

	em.destroy_entity( e1->get_id() );
	EXPECT_EQ( 1, physics_manager.get_rigid_body_count() );
	EXPECT_EQ( 1u, em.get_system< core::ecs::PhysicsSystem >()->debug_entity_count() );

	// 残った Entity の剛体はそのまま動く
	EXPECT_TRUE( e2->get_component< core::ecs::RigidBodyComponent >()->handle.is_valid() );
	em.update();
	EXPECT_EQ( 1, physics_manager.get_rigid_body_count() );
}

/**
 * RigidBodyComponent を外すと剛体が解放され、付け直すと作り直されることを検証する
 */
TEST( EcsTest, RemoveRigidBodyComponentReleasesRigidBody )
{
	core::physics::PhysicsManager physics_manager;
	core::ecs::EntityManager em;
	em.add_system< core::ecs::PhysicsSystem >( 0, & physics_manager );

	auto* e = create_physics_entity( em );
	em.update();
	ASSERT_EQ( 1, physics_manager.get_rigid_body_count() );

	e->remove_component< core::ecs::RigidBodyComponent >();
	EXPECT_EQ( 0, physics_manager.get_rigid_body_count() );

	e->add_component< core::ecs::RigidBodyComponent >();
	em.update();
	EXPECT_EQ( 1, physics_manager.get_rigid_body_count() );

	// TransformComponent を外しても PhysicsSystem の対象から外れるので、剛体は解放される
	e->remove_component< core::ecs::TransformComponent >();
	EXPECT_EQ( 0, physics_manager.get_rigid_body_count() );
	EXPECT_FALSE( e->get_component< core::ecs::RigidBodyComponent >()->handle.is_valid() );
}

/**
 * clear()（シーンを替えるとき GameMain が呼ぶ）で剛体がすべて解放され、その後も同じ物理の世界を使えることを検証する
 */
TEST( EcsTest, ClearReleasesRigidBodies )
{
	core::physics::PhysicsManager physics_manager;
	core::ecs::EntityManager em;

	// 1 つ目のシーン
	em.add_system< core::ecs::PhysicsSystem >( 0, & physics_manager );
	create_physics_entity( em );
	create_physics_entity( em );
	em.update();
	ASSERT_EQ( 2, physics_manager.get_rigid_body_count() );

	em.clear();
	EXPECT_EQ( 0, physics_manager.get_rigid_body_count() );

	// 2 つ目のシーン
	em.add_system< core::ecs::PhysicsSystem >( 0, & physics_manager );
	create_physics_entity( em );
	em.update();
	EXPECT_EQ( 1, physics_manager.get_rigid_body_count() );
}

/**
 * PhysicsSystem を取り除いたとき・EntityManager を壊したときにも剛体が解放されることを検証する
 */
TEST( EcsTest, RemoveSystemAndDestructorReleaseRigidBodies )
{
	core::physics::PhysicsManager physics_manager;

	{
		core::ecs::EntityManager em;
		em.add_system< core::ecs::PhysicsSystem >( 0, & physics_manager );
		auto* e = create_physics_entity( em );
		em.update();
		ASSERT_EQ( 1, physics_manager.get_rigid_body_count() );

		em.remove_system< core::ecs::PhysicsSystem >();
		EXPECT_EQ( 0, physics_manager.get_rigid_body_count() );
		EXPECT_FALSE( e->get_component< core::ecs::RigidBodyComponent >()->handle.is_valid() );

		em.add_system< core::ecs::PhysicsSystem >( 0, & physics_manager );
		em.update();
		ASSERT_EQ( 1, physics_manager.get_rigid_body_count() );
	}

	EXPECT_EQ( 0, physics_manager.get_rigid_body_count() );
}

/**
 * 描く System は update() では動かず、render() で動くことを検証する
 *
 * 以前は描く System も update() で動き、フレームの頭の画面のクリアに描画を消されていた（ECS のシーンが真っ黒）
 */
TEST( EcsTest, RenderSystemRunsOnlyInRender )
{
	core::ecs::EntityManager entity_manager;	// テストごとに作る（以前はシングルトンを共有していた）
	auto em = & entity_manager;
	em->clear();

	em->add_system< CountSystem >();
	em->add_system< RenderCountSystem >( core::ecs::RENDER_PRIORITY );

	auto* e = em->create_entity();
	e->add_component< core::ecs::TransformComponent >();

	em->update();
	EXPECT_EQ( 1, em->get_system< CountSystem >()->update_count );
	EXPECT_EQ( 0, em->get_system< RenderCountSystem >()->update_count );

	em->render();
	EXPECT_EQ( 1, em->get_system< CountSystem >()->update_count );
	EXPECT_EQ( 1, em->get_system< RenderCountSystem >()->update_count );

	em->clear();
}

/**
 * 部品・System の型の番号が、型ごとに 1 つに決まり、型が違えば違うことを検証する
 *
 * 以前は typeid( T ).hash_code() で、呼ぶたびに計算していた（衝突もし得た）。const の有無は区別しない（以前の typeid と同じ）
 */
TEST( EcsTest, TypeIdsAreStableAndDistinct )
{
	using namespace core::ecs;

	EXPECT_EQ( get_component_type_id< TransformComponent >(), get_component_type_id< TransformComponent >() );
	EXPECT_EQ( get_component_type_id< TransformComponent >(), get_component_type_id< const TransformComponent >() );
	EXPECT_NE( get_component_type_id< TransformComponent >(), get_component_type_id< RigidBodyComponent >() );
	EXPECT_NE( get_component_type_id< RigidBodyComponent >(), get_component_type_id< ParticleSystemComponent >() );

	EXPECT_EQ( get_system_type_id< CountSystem >(), get_system_type_id< CountSystem >() );
	EXPECT_NE( get_system_type_id< CountSystem >(), get_system_type_id< DualCountSystem >() );
}

/**
 * まだ一度も足していない型の部品を引いても nullptr が返り、その後に足せば引けることを検証する
 *
 * 以前は operator[] で、引くだけで未登録の型の空の一覧を作っていた
 */
TEST( EcsTest, GetComponentOfNeverAddedTypeReturnsNull )
{
	struct NeverAddedComponent : public core::ecs::Component { int value = 7; };

	core::ecs::EntityManager entity_manager;
	auto* e = entity_manager.create_entity();

	EXPECT_EQ( nullptr, e->get_component< NeverAddedComponent >() );
	EXPECT_EQ( nullptr, static_cast< const core::ecs::Entity* >( e )->get_component< NeverAddedComponent >() );

	ASSERT_NE( nullptr, e->add_component< NeverAddedComponent >() );
	ASSERT_NE( nullptr, e->get_component< NeverAddedComponent >() );
	EXPECT_EQ( 7, e->get_component< NeverAddedComponent >()->value );

	e->remove_component< NeverAddedComponent >();
	EXPECT_EQ( nullptr, e->get_component< NeverAddedComponent >() );
}
/**
 * remove_system が、足していない System では何もせず、足した System だけを外し、ほかの System は動き続けることを検証する
 *
 * 以前は 1 引数の erase( remove( ... ) ) で、一覧に無いと end() を消す未定義動作になり得た
 */
TEST( EcsTest, RemoveSystem )
{
	core::ecs::EntityManager entity_manager;

	// 何も足していないときに外しても何も起きない
	entity_manager.remove_system< CountSystem >();
	EXPECT_EQ( nullptr, entity_manager.get_system< CountSystem >() );

	entity_manager.add_system< CountSystem >( 0 );
	entity_manager.add_system< RenderCountSystem >( core::ecs::RENDER_PRIORITY + 1 );

	// 足していない System を外しても、足した System はそのまま
	entity_manager.remove_system< DualCountSystem >();
	ASSERT_NE( nullptr, entity_manager.get_system< CountSystem >() );
	ASSERT_NE( nullptr, entity_manager.get_system< RenderCountSystem >() );

	auto* e = entity_manager.create_entity();
	e->add_component< core::ecs::TransformComponent >();

	entity_manager.remove_system< CountSystem >();
	EXPECT_EQ( nullptr, entity_manager.get_system< CountSystem >() );

	// 残った System は動き続ける
	entity_manager.update();
	entity_manager.render();
	ASSERT_NE( nullptr, entity_manager.get_system< RenderCountSystem >() );
	EXPECT_EQ( 1, entity_manager.get_system< RenderCountSystem >()->update_count );

	// 二度外しても何も起きない。外した後に足し直せる
	entity_manager.remove_system< CountSystem >();
	entity_manager.add_system< CountSystem >( 0 );
	entity_manager.update();
	ASSERT_NE( nullptr, entity_manager.get_system< CountSystem >() );
	EXPECT_EQ( 1, entity_manager.get_system< CountSystem >()->update_count );
}

/**
 * 部品のポインタは、ほかの Entity が作られ・消えても動かない（部品を型ごとの置き場に値で持つようにした後も）
 *
 * 剛体の userPointer の RigidBodyComponent*・GraphicsManager のカメラの部品・シーンのメンバが、部品のポインタを持ち続けるため
 */
TEST( EcsTest, ComponentPointersStayValidWhenOtherEntitiesComeAndGo )
{
	core::ecs::EntityManager entity_manager;

	auto* keeper = entity_manager.create_entity();
	auto* keeper_transform = keeper->add_component< core::ecs::TransformComponent >();
	keeper_transform->transform.get_position().set( 1.f, 2.f, 3.f );

	// 置き場のページを何枚も使うほど作り、半分を消し、また作る
	std::vector< core::ecs::EntityId > others;

	for ( int i = 0; i < 3000; i++ )
	{
		auto* e = entity_manager.create_entity();
		e->add_component< core::ecs::TransformComponent >();
		others.push_back( static_cast< core::ecs::EntityId >( e->get_id() ) );
	}

	for ( std::size_t i = 0; i < others.size(); i += 2 )
	{
		entity_manager.destroy_entity( others[ i ] );
	}

	for ( int i = 0; i < 3000; i++ )
	{
		entity_manager.create_entity()->add_component< core::ecs::TransformComponent >();
	}

	EXPECT_EQ( keeper, entity_manager.find( static_cast< core::ecs::EntityId >( keeper->get_id() ) ) );
	EXPECT_EQ( keeper_transform, keeper->get_component< core::ecs::TransformComponent >() );
	EXPECT_EQ( 2.f, keeper_transform->transform.get_position().y() );
	EXPECT_EQ( 1u + 1500u + 3000u, entity_manager.debug_entity_count() );
}


namespace {

/// 回した対象の番号と、組に持っている部品のポインタが本物と同じかを記録する System
class VisitRecordSystem : public core::ecs::System< core::ecs::TransformComponent, CountedComponent >
{
public:
	std::vector< core::ecs::EntityId > visited;
	int mismatch_count = 0;

	void update() override
	{
		visited.clear();

		for ( auto& [ id, tuple ] : get_component_list() )
		{
			visited.push_back( id );

			const auto* entity = get_entity_manager()->find( id );

			if ( ! entity
				|| std::get< core::ecs::TransformComponent* >( tuple ) != entity->get_component< core::ecs::TransformComponent >()
				|| std::get< CountedComponent* >( tuple ) != entity->get_component< CountedComponent >() )
			{
				mismatch_count++;
			}
		}

		std::sort( visited.begin(), visited.end() );
	}
};

} // namespace

/**
 * System の対象の一覧は、途中の Entity を外しても（末尾と入れ替えても）、残りを一度ずつ・正しい部品で回す。
 * 入れ替えで動いた Entity も、後から正しく外せる
 */
TEST( EcsTest, SystemListStaysCorrectAfterSwapRemove )
{
	core::ecs::EntityManager entity_manager;
	entity_manager.add_system< VisitRecordSystem >();
	auto* system = entity_manager.get_system< VisitRecordSystem >();

	std::vector< core::ecs::Entity* > entities;

	for ( int i = 0; i < 6; i++ )
	{
		auto* e = entity_manager.create_entity();
		e->add_component< core::ecs::TransformComponent >();
		e->add_component< CountedComponent >();
		entities.push_back( e );
	}

	const auto id = [ & ] ( int i ) { return static_cast< core::ecs::EntityId >( entities[ i ]->get_id() ); };

	// 先頭・途中を外す（末尾の Entity が前に動く）
	entity_manager.destroy_entity( id( 0 ) );
	entities[ 2 ]->remove_component< CountedComponent >();

	entity_manager.update();
	EXPECT_EQ( ( std::vector< core::ecs::EntityId >{ id( 1 ), id( 3 ), id( 4 ), id( 5 ) } ), system->visited );
	EXPECT_EQ( 0, system->mismatch_count );

	// 前に動いた末尾の Entity（5）を外し、外した部品を足し直す
	entity_manager.destroy_entity( id( 5 ) );
	entities[ 2 ]->add_component< CountedComponent >();

	entity_manager.update();
	EXPECT_EQ( ( std::vector< core::ecs::EntityId >{ id( 1 ), id( 2 ), id( 3 ), id( 4 ) } ), system->visited );
	EXPECT_EQ( 0, system->mismatch_count );
	EXPECT_EQ( 4u, system->debug_entity_count() );

	// 全部外すと空になる
	for ( int i : { 1, 2, 3, 4 } )
	{
		entity_manager.destroy_entity( id( i ) );
	}

	entity_manager.update();
	EXPECT_TRUE( system->visited.empty() );
	EXPECT_EQ( 0u, system->debug_entity_count() );
}

TEST( EcsTest, 部品の組を持つ物だけを回す )
{
	core::ecs::EntityManager manager;
	int count = 0;
	auto count_up = [&] ( core::ecs::EntityId, core::ecs::TransformComponent&, core::ecs::RigidBodyComponent& ) { ++count; };
	manager.for_each< core::ecs::TransformComponent, core::ecs::RigidBodyComponent >( count_up );    // まだ誰も持たない
	EXPECT_EQ( count, 0 );

	manager.create_entity()->add_component< core::ecs::TransformComponent >();
	auto* both = manager.create_entity();
	both->add_component< core::ecs::TransformComponent >()->scale = core::math::Vector( 2.f, 2.f, 2.f );
	both->add_component< core::ecs::RigidBodyComponent >()->mass = 3.f;
	manager.for_each< core::ecs::TransformComponent, core::ecs::RigidBodyComponent >( [&] ( core::ecs::EntityId id, core::ecs::TransformComponent& t, core::ecs::RigidBodyComponent& b )
	{
		count_up( id, t, b );
		EXPECT_EQ( id, both->get_id() );
		EXPECT_FLOAT_EQ( t.scale.x(), 2.f );
		EXPECT_FLOAT_EQ( b.mass, 3.f );
	} );
	EXPECT_EQ( count, 1 );
}

// ---- 段階ごとの更新 ----

namespace
{

/// 動いた順を記録する System（番号ごとに別の型）
template< int Name >
class OrderSystem : public core::ecs::System< core::ecs::TransformComponent >
{
private:
	std::vector< int >& order_;

public:
	explicit OrderSystem( std::vector< int >& order ) : order_( order ) { }
	void update() override { order_.push_back( Name ); }
};

} // namespace

TEST( EntityManagerPhaseTest, 優先度の範囲の_System_だけを順に動かし_描く_System_は動かさない )
{
	std::vector< int > order;
	core::ecs::EntityManager manager;

	manager.add_system< OrderSystem< 30 > >( 30, order );
	manager.add_system< OrderSystem< 10 > >( 10, order );
	manager.add_system< OrderSystem< -20 > >( core::ecs::RENDER_PRIORITY, order );
	manager.add_system< OrderSystem< 21 > >( 21, order );

	std::vector< int > after;
	manager.update( 10, 21, [ & after ] ( const core::ecs::BaseSystem& system ) { after.push_back( system.get_priority() ); } );

	EXPECT_EQ( order, ( std::vector< int >{ 10, 21 } ) );
	EXPECT_EQ( after, ( std::vector< int >{ 10, 21 } ) );

	manager.update( 22, 30 );
	EXPECT_EQ( order, ( std::vector< int >{ 10, 21, 30 } ) );

	manager.update();
	EXPECT_EQ( order, ( std::vector< int >{ 10, 21, 30, 10, 21, 30 } ) );

	manager.render();
	EXPECT_EQ( order.back(), -20 );
}
