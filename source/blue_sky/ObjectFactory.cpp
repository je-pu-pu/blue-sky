#include "ObjectFactory.h"

#include <core/physics/PhysicsManager.h>
#include <blue_sky/ecs/ObjectRules.h>
#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/DebugLog.h>
#include <blue_sky/graphics/ResourceLoader.h>
#include <blue_sky/graphics/Model.h>

#include <blue_sky/ecs/EntityObject.h>
#include <blue_sky/ecs/ObjectBody.h>
#include <blue_sky/ecs/component/CollisionTraitsComponent.h>
#include <blue_sky/ecs/component/ObjectRenderComponent.h>
#include <blue_sky/ecs/component/PhysicsBodyComponent.h>
#include <blue_sky/ecs/component/SimpleObjectComponent.h>
#include <blue_sky/ecs/component/StaticObjectComponent.h>
#include <blue_sky/ecs/component/PickupComponent.h>
#include <blue_sky/ecs/component/ContactCacheComponent.h>
#include <blue_sky/ecs/component/SwitchComponent.h>
#include <blue_sky/ecs/component/SoundComponent.h>
#include <blue_sky/ecs/component/StageActionComponent.h>
#include <blue_sky/ecs/component/TargetMoverComponent.h>
#include <blue_sky/ecs/MoveToTarget.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/SystemPhase.h>
#include <blue_sky/ecs/component/PlayerControlComponent.h>
#include <blue_sky/ecs/system/ContactSystem.h>
#include <blue_sky/ecs/system/ObjectAnimationSystem.h>
#include <blue_sky/ecs/system/MoveToTargetSystem.h>
#include <blue_sky/ecs/system/ObjectRenderDataSystem.h>
#include <blue_sky/ecs/system/PhysicsSyncSystem.h>
#include <blue_sky/ecs/system/SoundSystem.h>
#include <blue_sky/ecs/system/TranslationSystem.h>
#include <blue_sky/ecs/system/SpinSystem.h>
#include <blue_sky/ecs/system/ContactCacheSystem.h>
#include <blue_sky/ecs/system/SwitchSystem.h>
#include <blue_sky/ecs/system/BalloonHoldSystem.h>
#include <blue_sky/ecs/component/BalloonHoldComponent.h>
#include <blue_sky/ecs/system/GirlSystem.h>
#include <blue_sky/ecs/component/GirlComponent.h>
#include <blue_sky/ecs/component/FlickerComponent.h>
#include <blue_sky/ecs/system/RobotBehaviorSystem.h>
#include <blue_sky/ecs/component/RobotBehaviorComponent.h>
#include <blue_sky/ecs/component/PatrolComponent.h>
#include <blue_sky/ecs/component/PlayerBehaviorComponent.h>
#include <blue_sky/ecs/component/PlayerInputComponent.h>
#include <blue_sky/ecs/system/PlayerBehaviorSystem.h>
#include <blue_sky/ecs/system/PlayerInputSystem.h>
#include <blue_sky/graphics/Line.h>

#include <core/ecs/EntityManager.h>
#include <core/ecs/component/TransformComponent.h>

#include <cstdio>
#include <map>
#include <set>
#include <typeinfo>

namespace blue_sky
{

namespace
{

/**
 * 本編の物体の剛体の作り方（以前の BulletPhysics::add_box_rigid_body・add_cylinder_rigid_body・add_capsule_rigid_body と同じ）
 *
 * 同じ種類・大きさの形を共有し、摩擦は Bullet の既定（0.5）、当たりの振り分けは Bullet の既定（動く物は全部と、動かない物は動く物とだけ当たる）。
 * 位置は transform に offset（足元から剛体の中心まで）を右から掛けたもの
 */
core::physics::RigidBodyCreateInfo make_body_info( core::physics::RigidBodyShapeType shape_type, const core::Vector& size, float_t mass, const core::Transform& transform, const core::Transform& offset )
{
	core::physics::RigidBodyCreateInfo info;
	info.shape_type = shape_type;
	info.shape_size = size;
	info.mass = mass;
	info.transform = transform;
	info.offset = offset;
	info.friction = core::physics::RigidBodyCreateInfo::BulletDefaultFriction;
	info.share_shape = true;
	info.use_default_collision_filter = true;

	return info;
}

} // namespace

ObjectFactory::ObjectFactory( core::ecs::EntityManager* entity_manager, core::physics::PhysicsManager* physics, graphics::ResourceLoader* resources, const GameObjectContext* context )
	: entity_manager_( entity_manager )
	, physics_( physics )
	, resources_( resources )
	, context_( context ? context : & default_context_ )
{
	default_context_.physics = physics;
}

void ObjectFactory::setup_systems()
{
	// 物体を扱う System（描く・目標へ動かす・当たり・剛体の位置の同期・種類ごとの振る舞い）
	// 動く順は system_phase（本編のシーンは ObjectUpdater が段階ごとに動かす）
	namespace phase = ecs::system_phase;

	entity_manager_->add_system< ecs::ObjectRenderDataSystem >( 0, resources_ );

	entity_manager_->add_system< ecs::PlayerInputSystem >( phase::PLAYER_INPUT, context_ );

	entity_manager_->add_system< ecs::PlayerBehaviorSystem >( phase::PLAYER, context_, resources_ );
	entity_manager_->add_system< ecs::BalloonHoldSystem >( phase::BALLOON, context_ );
	entity_manager_->add_system< ecs::GirlSystem >( phase::GIRL, context_ );
	entity_manager_->add_system< ecs::RobotBehaviorSystem >( phase::ROBOT, context_, resources_ );
	entity_manager_->add_system< ecs::ObjectAnimationSystem >( phase::ANIMATION );
	entity_manager_->add_system< ecs::TranslationSystem >( phase::TRANSLATION, context_ );
	entity_manager_->add_system< ecs::ContactCacheSystem >( phase::CONTACT_CACHE, context_ );
	entity_manager_->add_system< ecs::SpinSystem >( phase::SPIN, context_ );
	entity_manager_->add_system< ecs::MoveToTargetSystem >( phase::MOVE_TO_TARGET, context_ );

	entity_manager_->add_system< ecs::PhysicsSyncSystem >( phase::PHYSICS_SYNC );

	entity_manager_->add_system< ecs::PlayerContactSystem >( phase::PLAYER_CONTACT, context_ );
	entity_manager_->add_system< ecs::ContactSystem >( phase::CONTACT, context_ );
	entity_manager_->add_system< ecs::SwitchSystem >( phase::SWITCH );
	entity_manager_->add_system< ecs::SoundSystem >( phase::SOUND, context_ );

	entity_manager_->add_system< ecs::HeldBalloonSystem >( phase::HELD_BALLOON, context_ );
}

ObjectFactory::EntityId ObjectFactory::create_static_box( const core::Vector& location )
{
	// 以前の StaticObject()（大きさ 0・質量 0 の箱）。モデルは種類の名前で読む（以前と同じ。スクリプトが後で差し替える）
	StaticObjectSpec spec;
	spec.kind = "static";
	spec.location = location;

	return create_static_object( spec );
}

ObjectFactory::EntityId ObjectFactory::create_medal( const core::Vector& location )
{
	// 以前の Medal : 2 x 2 x 2・硬くない（当たりの応答なし・重力 0）・足元と剛体の中心が同じ・1 秒に 90 度回る。プレイヤーが拾う
	ObjectSpec spec;
	spec.kind = "medal";
	spec.location = location;
	spec.size = Vector( 2.f, 2.f, 2.f );
	spec.mass = 1.f;
	spec.is_hard = false;
	spec.is_block = false;
	spec.height_offset = 0.f;
	spec.is_kinematic = true;	// 物理では動かない（重力 0・当たりの応答なし）。向きは SpinSystem が毎フレーム書く

	const EntityId id = create_entity_object( spec );
	core::ecs::Entity* entity = entity_manager_->find( id );

	entity->add_component< ecs::PickupComponent >()->kind = ecs::PickupKind::MEDAL;
	entity->add_component< ecs::SpinComponent >()->degree_per_second = 90.f;

	return id;
}

ObjectFactory::EntityId ObjectFactory::create_goal( const core::Vector& location )
{
	// 以前の Goal : 4 x 2 x 4・硬い・着地しても死なない足場・重力 0・やり直すと質量 100（作ったときは 1）。
	// 当たりでは何も起こさない（ゴールしたかはシーンがプレイヤーとの接触で調べる）。目標地点に着いたら止まる
	ObjectSpec spec;
	spec.kind = "goal";
	spec.location = location;
	spec.size = Vector( 4.f, 2.f, 4.f );
	spec.mass = 1.f;
	spec.is_safe_footing = true;
	spec.has_default_gravity = true;
	spec.gravity = Vector::Zero;
	spec.restart_mass = 100.f;

	return create_entity_object( spec );
}

ObjectFactory::EntityId ObjectFactory::create_rocket( const core::Vector& location )
{
	// 以前の Rocket : 0.2 x 1 x 0.2・硬い（ぶつかる）が壁にはならない・地球の重力。
	// プレイヤーが触れると持ち物が増え、ロケットは消えて当たりの応答も消える（やり直すと戻る）
	ObjectSpec spec;
	spec.kind = "rocket";
	spec.location = location;
	spec.size = Vector( 0.2f, 1.f, 0.2f );
	spec.mass = 1.f;
	spec.is_hard = true;
	spec.is_block = false;

	const EntityId id = create_entity_object( spec );
	auto* pickup = entity_manager_->find( id )->add_component< ecs::PickupComponent >();
	pickup->kind = ecs::PickupKind::ROCKET;
	pickup->disable_contact_on_pickup = true;

	return id;
}

ObjectFactory::EntityId ObjectFactory::create_umbrella( const core::Vector& location )
{
	// 以前の Umbrella : 2 x 2 x 2・硬くない（当たりの応答なし・重力 0）。プレイヤーが触れると消える（持ち物は増えない）
	ObjectSpec spec;
	spec.kind = "umbrella";
	spec.location = location;
	spec.size = Vector( 2.f, 2.f, 2.f );
	spec.mass = 1.f;
	spec.is_hard = false;
	spec.is_block = false;

	const EntityId id = create_entity_object( spec );
	entity_manager_->find( id )->add_component< ecs::PickupComponent >()->kind = ecs::PickupKind::UMBRELLA;

	return id;
}

ObjectFactory::EntityId ObjectFactory::create_stone( const core::Vector& location )
{
	// 以前の Stone : 0.2 x 0.2 x 0.2・硬い（ぶつかる）が壁にはならない・重力 ( 0, -8, 0 )・質量 1・1 フレームに 1 度回る。
	// プレイヤーが触れると拾われて消え、投げられると生き返る。敵・風船・スイッチに当たると相手が反応する
	ObjectSpec spec;
	spec.kind = "stone";
	spec.location = location;
	spec.size = Vector( 0.2f, 0.2f, 0.2f );
	spec.mass = 1.f;
	spec.is_hard = true;
	spec.is_block = false;
	spec.has_default_gravity = true;
	spec.gravity = Vector( 0.f, -8.f, 0.f );

	const EntityId id = create_entity_object( spec );
	core::ecs::Entity* entity = entity_manager_->find( id );

	entity->add_component< ecs::ThrowableComponent >();
	entity->add_component< ecs::SpinComponent >()->degree_per_frame = 1.f;

	return id;
}

ObjectFactory::EntityId ObjectFactory::create_switch( const core::Vector& location )
{
	// 以前の Switch : 0.6 x 0.9 x 0.6・硬い・壁になる・地球の重力・作ったときの質量 1。やり直すと 切 に戻り、
	// "Off" のアニメーション・回らない（回転のしやすさ 0）・摩擦 1.5・質量 100。プレイヤーと速く飛ぶ石で入・切が変わる
	ObjectSpec spec;
	spec.kind = "switch";
	spec.location = location;
	spec.size = Vector( 0.6f, 0.9f, 0.6f );
	spec.mass = 1.f;
	spec.restart_mass = 100.f;
	spec.restart_friction = 1.5f;
	spec.restart_angular_factor = 0.f;

	const EntityId id = create_entity_object( spec );
	core::ecs::Entity* entity = entity_manager_->find( id );

	entity->add_component< ecs::SwitchComponent >();
	entity->add_component< ecs::StageActionComponent >();
	entity->add_component< ecs::SoundComponent >();
	entity->add_component< ecs::ContactCacheComponent >();

	return id;
}

ObjectFactory::EntityId ObjectFactory::create_balloon( const core::Vector& location )
{
	// 以前の Balloon : 1.5 x 1.5 x 1.5・硬くない（当たりの応答なし・重力 0・壁にならない）・着地しても死なない足場・足元と剛体の中心が同じ・質量 1。
	// 始めの位置でふわふわと上下しながら回り、プレイヤーが触れるとつかまれて手元に付いて行く（BalloonHoldSystem）。石が当たると割れる
	ObjectSpec spec;
	spec.kind = "balloon";
	spec.location = location;
	spec.size = Vector( 1.5f, 1.5f, 1.5f );
	spec.mass = 1.f;
	spec.is_hard = false;
	spec.is_block = false;
	spec.is_safe_footing = true;
	spec.height_offset = 0.f;
	spec.is_kinematic = true;	// 物理では動かない（重力 0・当たりの応答なし）。位置と向きは BalloonHoldSystem が毎フレーム書く

	const EntityId id = create_entity_object( spec );
	entity_manager_->find( id )->add_component< ecs::BalloonHoldComponent >();
	entity_manager_->find( id )->add_component< ecs::SoundComponent >();

	// 線に影を落とさせる（以前の Balloon::set_model。モデルは風船どうしで共有している）
	if ( Model* model = get_ref( id ).get_model(); model && model->get_line() )
	{
		model->get_line()->set_cast_shadow( true );
	}

	return id;
}

ObjectFactory::EntityId ObjectFactory::create_girl( const core::Vector& location )
{
	// 以前の Girl : 0.5 x 1.5 x 0.5・硬い・重力 0・質量 1。やり直すと回らない（回転のしやすさ 0）・摩擦 0 で立つ。
	// アクション "float" で浮き、浮く中心でふわふわと上下する（GirlSystem）。当たりでは何も起こさない
	ObjectSpec spec;
	spec.kind = "girl";
	spec.location = location;
	spec.size = Vector( 0.5f, 1.5f, 0.5f );
	spec.mass = 1.f;
	spec.has_default_gravity = true;
	spec.gravity = Vector::Zero;
	spec.restart_angular_factor = 0.f;
	spec.restart_friction = 0.f;

	const EntityId id = create_entity_object( spec );
	core::ecs::Entity* entity = entity_manager_->find( id );

	entity->add_component< ecs::GirlComponent >();
	entity->add_component< ecs::FlickerComponent >();

	return id;
}

ObjectFactory::EntityId ObjectFactory::create_robot( const core::Vector& location )
{
	// 以前の Robot : 1 x 2 x 0.5・硬い・地球の重力・作ったときの質量 1。やり直すと質量 50・回らない・摩擦 0 で立つ。
	// 行動（立つ・回る・注目・追う・止まる・浮く）は RobotBehaviorComponent にまとめて持ち、RobotBehaviorSystem が動かす。追う相手は set_robot_target で渡す
	ObjectSpec spec;
	spec.kind = "robot";
	spec.location = location;
	spec.size = Vector( 1.f, 2.f, 0.5f );
	spec.mass = 1.f;
	spec.restart_mass = 50.f;
	spec.restart_angular_factor = 0.f;
	spec.restart_friction = 0.f;

	const EntityId id = create_entity_object( spec );
	core::ecs::Entity* entity = entity_manager_->find( id );

	auto* robot = entity->add_component< ecs::RobotBehaviorComponent >();
	entity->add_component< ecs::SoundComponent >();
	entity->add_component< ecs::PatrolComponent >()->move_speed = ecs::RobotBehaviorComponent::PatrolSpeed;
	entity->add_component< ecs::FlickerComponent >();

	// 見た目ごとのテクスチャ（Look の順）。名前のテクスチャが無ければ media/model/<名前>.png を読んで登録する。無ければ空のハンドル
	if ( resources_ )
	{
		static constexpr const char_t* texture_names[] = { "robot", "robot-warn", "robot-error", "robot-tender" };

		for ( int i = 0; i < static_cast< int >( ecs::RobotBehaviorComponent::Look::MAX ); i++ )
		{
			resources_->get_texture( texture_names[ i ] );
			robot->textures[ i ] = resources_->get_texture_handle( texture_names[ i ] );
		}
	}

	return id;
}

ObjectFactory::EntityId ObjectFactory::create_ladder( const core::Vector& location )
{
	// 以前の Ladder : 0.4 x 5 x 0.2・硬くない（当たりの応答なし・重力 0・壁にならない）・作ったときの質量 1、やり直すと 0（動かない）。
	// プレイヤーが触れると梯子につかまり、梯子は（最近触れていなければ）触れた音を鳴らす
	ObjectSpec spec;
	spec.kind = "ladder";
	spec.location = location;
	spec.size = Vector( 0.4f, 5.f, 0.2f );
	spec.mass = 1.f;
	spec.is_hard = false;
	spec.is_block = false;
	spec.restart_mass = 0.f;

	const EntityId id = create_entity_object( spec );
	core::ecs::Entity* entity = entity_manager_->find( id );

	entity->add_component< ecs::LadderComponent >();
	entity->add_component< ecs::SoundComponent >();
	entity->add_component< ecs::ContactCacheComponent >();

	return id;
}

std::optional< ObjectFactory::EntityId > ObjectFactory::create_object( const string_t& kind, const core::Vector& location )
{
	// 種類の名前 → 作り方
	static const std::unordered_map< string_t, EntityId ( ObjectFactory::* )( const core::Vector& ) > creators =
	{
		{ "static", & ObjectFactory::create_static_box },
		{ "medal", & ObjectFactory::create_medal },
		{ "goal", & ObjectFactory::create_goal },
		{ "rocket", & ObjectFactory::create_rocket },
		{ "umbrella", & ObjectFactory::create_umbrella },
		{ "stone", & ObjectFactory::create_stone },
		{ "switch", & ObjectFactory::create_switch },
		{ "balloon", & ObjectFactory::create_balloon },
		{ "girl", & ObjectFactory::create_girl },
		{ "robot", & ObjectFactory::create_robot },
		{ "ladder", & ObjectFactory::create_ladder },
	};

	if ( const auto i = creators.find( kind ); i != creators.end() )
	{
		return ( this->*i->second )( location );
	}

	// 失敗を黙って無視しない（CLAUDE.md の「失敗の扱い」）。プレイヤーは create_player で作る（名前からは作らない。以前もシーンが作っていた）
	debug_log( "[Object] 知らないクラス名のオブジェクトは作れません: " + kind );

	return std::nullopt;
}

ObjectFactory::EntityId ObjectFactory::create_static_object( std::stringstream& ss )
{
	string_t object_name;
	float_t x = 0, y = 0, z = 0, rx = 0, ry = 0, rz = 0;

	ss >> object_name >> x >> y >> z >> rx >> ry >> rz;

	return create_static_object( object_name, Vector( x, y, z ), Vector( rx, ry, rz ) );
}

ObjectFactory::EntityId ObjectFactory::create_static_object( const string_t& object_name, const Vector& location, const Vector& rotation )
{
	// 種類ごとの大きさと質量（以前の ActiveObjectManager::create_static_object と同じ。無い種類は大きさ 0・質量 0）
	static const std::unordered_map< string_t, Vector > size_map =
	{
		{ "soda-can-1",      Vector(  0.07f, 0.12f, 0.07f ) },
		{ "wall-1",          Vector(  4.f,   1.75f, 0.2f  ) },
		{ "wall-2",          Vector(  8.f,   2.5f,  0.2f  ) },
		{ "wall-3",          Vector(  4.f,   2.5f,  0.2f  ) },
		{ "outdoor-unit",    Vector(  0.7f,  0.6f,  0.24f ) },
		{ "building-20",     Vector( 10.f,  20.f,  10.f   ) },
		{ "building-200",    Vector( 80.f, 200.f,  60.f   ) },
		{ "board-1",         Vector(  4.f,   0.2f,  0.8f  ) },
		{ "box-5x5x5",       Vector(  5.f,   5.f,   5.f   ) },
		{ "box-2x2x2",       Vector(  2.f,   2.f,   2.f   ) },
		{ "robot-dead-body", Vector(  0.8f,  2.f,   0.5f  ) },
	};

	static const std::unordered_map< string_t, float_t > mass_map =
	{
		{ "soda-can-1",      50.f  },
		{ "board-1",         20.f  },
		{ "box-5x5x5",       1.f   },
		{ "box-2x2x2",       100.f },
		{ "robot-dead-body", 10.f  },
		{ "wall-3",          100.f },
	};

	StaticObjectSpec spec;
	spec.kind = object_name;
	spec.shape = object_name == "soda-can-1" ? Shape::CYLINDER : Shape::BOX;
	spec.location = location;
	spec.rotation = rotation;
	spec.direction_degree = rotation.x();		// 以前と同じ（4 つ目の数が向きになる）

	if ( auto i = size_map.find( object_name ); i != size_map.end() )
	{
		spec.size = i->second;
	}

	if ( auto i = mass_map.find( object_name ); i != mass_map.end() )
	{
		spec.mass = i->second;
	}

	const EntityId id = create_static_object( spec );

	if ( object_name == "box-2x2x2" )
	{
		get_ref( id ).set_friction( 10.f );
	}

	return id;
}

ObjectFactory::EntityId ObjectFactory::create_static_object( const StaticObjectSpec& spec )
{
	ObjectSpec s = spec;
	s.is_static_object = true;

	return create_entity_object( s );
}

ObjectFactory::EntityId ObjectFactory::create_entity_object( const ObjectSpec& spec )
{
	setup_systems();

	core::ecs::Entity* entity = entity_manager_->create_entity();
	const EntityId id = static_cast< EntityId >( entity->get_id() );

	// 位置の正（Transform の既定の回転は 0 なので、単位にしてから入れる）
	auto* transform = entity->add_component< core::ecs::TransformComponent >();
	transform->transform.set_identity();

	// 始めの位置に置いてから剛体を作る（以前は原点に作り、やり直しで始めの位置へ動かしていた。
	// 多く作ると、原点に重なった剛体どうしの組を広い判定が作るたびに全部調べ、1 万個で 7 秒かかった）
	transform->transform.set_position( spec.location );

	auto* state = entity->add_component< ecs::SimpleObjectComponent >();
	state->kind = spec.kind;
	// やり直したときの重力（以前の GameObject::get_default_gravity : 硬い物は地球の重力、硬くない物は 0。種類によって上書き）
	state->default_gravity = spec.has_default_gravity ? spec.gravity : ( spec.is_hard ? ecs::object_body::GravityDefault : Vector::Zero );
	state->restart_mass = spec.restart_mass;
	state->restart_friction = spec.restart_friction;
	state->restart_angular_factor = spec.restart_angular_factor;

	{
		ecs::EntityObject object( entity );
		object.set_start_location( spec.location );
		object.set_start_rotation( spec.rotation.x(), spec.rotation.y(), spec.rotation.z() );
		object.set_start_direction_degree( spec.direction_degree );
	}

	// 剛体（以前の ActiveObjectPhysics::add_active_object_as_box・cylinder と同じ大きさ・ずれ。硬くない物は当たりの応答を消す）
	if ( physics_ && spec.shape != Shape::NONE )
	{
		const float_t w = spec.size.x(), h = spec.size.y(), d = spec.size.z();

		Transform offset;
		offset.set_identity();
		offset.set_position( Vector( 0, h / 2, 0 ) );

		const Vector half( w / 2.f, h / 2.f, d / 2.f );

		auto info = make_body_info( spec.shape == Shape::CYLINDER ? core::physics::RigidBodyShapeType::Cylinder : core::physics::RigidBodyShapeType::Box, half, spec.mass, transform->transform, offset );

		// 位置で動かす物は、物理で積分せず、動かない物・ほかの位置で動かす物との組を広い判定が作らない（プレイヤー・石とは今までどおり当たる）
		info.is_kinematic = spec.is_kinematic;

		core::physics::RigidBody owner = physics_->create_rigid_body( info );

		if ( ! spec.is_hard )
		{
			ecs::object_body::set_no_contact_response( owner, true );	// 以前の ActiveObjectPhysics::set_active_object_info_to_rigid_body
		}

		if ( spec.is_static_object )
		{
			ecs::object_body::set_mass( owner, spec.mass );			// 以前の create_static_object は作った後にもう一度設定していた（同じ値）
		}

		owner.set_entity_tag( id );

		auto* body_component = entity->add_component< ecs::PhysicsBodyComponent >();
		body_component->owner = std::move( owner );
		body_component->height_offset = spec.height_offset >= 0.f ? spec.height_offset : h * 0.5f;	// 以前の GameObject::get_height_offset（既定は当たりの高さの半分）
	}

	// 目標地点・向きへ動かす（ActiveObject を持たないので、MoveToTargetSystem が部品を直接動かす）
	entity->add_component< ecs::TargetMoverComponent >();

	// 当たりの性質（以前は種類ごとのクラスの仮想関数）と、動かない物の印
	{
		auto* traits = entity->add_component< ecs::CollisionTraitsComponent >();
		traits->is_hard = spec.is_hard;
		traits->is_block = spec.is_block;
		traits->is_safe_footing = spec.is_safe_footing;
		traits->is_ghost = spec.is_ghost;
	}

	if ( spec.is_static_object )
	{
		entity->add_component< ecs::StaticObjectComponent >();
	}

	auto* render = entity->add_component< ecs::ObjectRenderComponent >();
	render->is_background = spec.is_static_object;

	if ( resources_ )
	{
		// 毎フレーム書き換える（world・前フレームの world）ので DYNAMIC にする
		render->object_constant_buffer = resources_->create_constant_buffer( sizeof( ObjectConstantBufferData ), ObjectConstantBuffer::SLOT, core::graphics::ConstantBufferUsage::DYNAMIC );
	}

	entity_object_list_.push_back( id );

	if ( resources_ && spec.load_model )
	{
		get_ref( id ).set_model( resources_->load_model( spec.kind.c_str() ) );
	}

	return id;
}

ObjectFactory::EntityId ObjectFactory::create_translation_object( const core::Vector& location, float_t width, float_t height, float_t depth, float_t speed )
{
	StaticObjectSpec spec;
	spec.kind = "box-5x5x5";
	spec.size = Vector( 5.f, 5.f, 5.f );
	spec.location = location;

	const EntityId id = create_static_object( spec );

	auto* translation = entity_manager_->find( id )->add_component< ecs::TranslationComponent >();
	translation->width = width;
	translation->height = height;
	translation->depth = depth;
	translation->speed = speed;

	return id;
}

ObjectFactory::EntityId ObjectFactory::create_area_switch( float_t w, float_t h, float_t d )
{
	ObjectSpec spec;
	spec.kind = "area-switch";
	spec.size = Vector( w, h, d );
	spec.mass = 1.f;
	spec.is_hard = false;
	spec.is_block = false;
	spec.is_ghost = true;
	spec.height_offset = 0.f;
	spec.load_model = false;		// 以前もモデルを設定していなかった（描かない）

	const EntityId id = create_entity_object( spec );
	core::ecs::Entity* entity = entity_manager_->find( id );

	auto* s = entity->add_component< ecs::SwitchComponent >();
	entity->add_component< ecs::StageActionComponent >();
	s->is_switched_by_stone = false;
	s->has_feedback = false;

	entity->add_component< ecs::ContactCacheComponent >();

	return id;
}

ObjectFactory::EntityId ObjectFactory::create_model_object( Model* model )
{
	StaticObjectSpec spec;
	spec.kind = "model";
	spec.shape = Shape::NONE;
	spec.load_model = false;

	const EntityId id = create_static_object( spec );

	get_ref( id ).set_model( model );

	return id;
}

std::vector< ObjectFactory::EntityId > ObjectFactory::find_all_of_kind( const string_t& kind ) const
{
	std::vector< EntityId > result;

	for ( const EntityId id : entity_object_list_ )
	{
		const core::ecs::Entity* entity = entity_manager_->find( id );
		const auto* state = entity ? entity->get_component< ecs::SimpleObjectComponent >() : nullptr;

		if ( state && state->kind == kind )
		{
			result.push_back( id );
		}
	}

	return result;
}

std::optional< ObjectFactory::EntityId > ObjectFactory::find_first_of_kind( const string_t& kind ) const
{
	for ( const EntityId id : entity_object_list_ )
	{
		const core::ecs::Entity* entity = entity_manager_->find( id );
		const auto* state = entity ? entity->get_component< ecs::SimpleObjectComponent >() : nullptr;

		if ( state && state->kind == kind )
		{
			return id;
		}
	}

	return std::nullopt;
}

void ObjectFactory::set_robot_target( EntityId robot, EntityId target_id )
{
	core::ecs::Entity* entity = entity_manager_->find( robot );

	if ( auto* behavior = entity ? entity->get_component< ecs::RobotBehaviorComponent >() : nullptr )
	{
		behavior->target_id = target_id;
	}
}

ObjectFactory::EntityId ObjectFactory::create_player()
{
	// 以前の Player : 0.5 x 1.75 x 0.5・硬い・壁になる・地球の重力・作ったときの質量 1（やり直すと 50・回らない・摩擦 0。PlayerObject::restart）
	ObjectSpec spec;
	spec.kind = "player";
	spec.size = Vector( ecs::PlayerBehaviorComponent::CollisionWidth, ecs::PlayerBehaviorComponent::CollisionHeight, ecs::PlayerBehaviorComponent::CollisionDepth );
	spec.mass = 1.f;
	spec.shape = Shape::NONE;		// 剛体はステージを読むときに作る（add_player_rigid_body）

	const EntityId id = create_entity_object( spec );
	core::ecs::Entity* entity = entity_manager_->find( id );

	entity->add_component< ecs::PlayerBehaviorComponent >();
	entity->add_component< ecs::PlayerInventoryComponent >();
	entity->add_component< ecs::PlayerInputComponent >();
	entity->add_component< ecs::PlayerControlComponent >();
	entity->add_component< ecs::SoundComponent >();
	entity->add_component< ecs::FlickerComponent >();

	// 自分の体は影を落とすためだけにある（カメラは体の中にあり、本体のパスでは面が裏を向いて描かれない）。
	// 面の向きを見ない筆のパスなどでは、体の内側の面が描かれてしまうので、カメラから見るパスには入れない
	if ( auto* render = entity->get_component< ecs::ObjectRenderComponent >() )
	{
		render->is_shadow_only = true;
	}

	return id;
}

void ObjectFactory::add_player_rigid_body( EntityId player )
{
	core::ecs::Entity* entity = entity_manager_->find( player );

	if ( ! physics_ || ! entity || ! entity->get_component< ecs::PlayerBehaviorComponent >() )
	{
		return;
	}

	const float_t w = ecs::PlayerBehaviorComponent::CollisionWidth;
	const float_t h = ecs::PlayerBehaviorComponent::CollisionHeight;
	const float_t d = ecs::PlayerBehaviorComponent::CollisionDepth;

	const float_t radius = std::max( w, d ) / 2.f;
	const float_t height = h - ( radius * 2.f );

	Transform offset;
	offset.set_identity();
	offset.set_position( Vector( 0, h / 2, 0 ) );

	auto* transform = entity->get_component< core::ecs::TransformComponent >();
	core::physics::RigidBody owner = physics_->create_rigid_body( make_body_info( core::physics::RigidBodyShapeType::Capsule, Vector( radius, height, 0.f ), 1.f, transform->transform, offset ) );
	owner.set_entity_tag( player );

	auto* body_component = entity->get_component< ecs::PhysicsBodyComponent >();

	if ( ! body_component )
	{
		body_component = entity->add_component< ecs::PhysicsBodyComponent >();
	}

	body_component->owner = std::move( owner );		// 前の剛体があれば、ここで世界から外れて消える
	body_component->height_offset = h * 0.5f;
}

void ObjectFactory::name( const string_t& name, EntityId id )
{
	named_object_map_[ name ] = id;
}

std::optional< ObjectFactory::EntityId > ObjectFactory::find( const string_t& name ) const
{
	auto i = named_object_map_.find( name );

	if ( i == named_object_map_.end() || ! entity_manager_->is_alive( i->second ) )
	{
		return std::nullopt;
	}

	return i->second;
}

GameObjectRef ObjectFactory::get_ref( EntityId id ) const
{
	return GameObjectRef( entity_manager_, resources_, id );
}

std::optional< GameObjectRef > ObjectFactory::find_ref( const string_t& name ) const
{
	if ( auto id = find( name ) )
	{
		return get_ref( * id );
	}

	return std::nullopt;
}

std::vector< string_t > ObjectFactory::describe_objects() const
{
	// 番号 → 種類（作った種類の名前。段階 6 まではプレイヤーが ActiveObject で、型の名前 "class blue_sky::Player" だった）
	std::map< EntityId, string_t > kinds;

	for ( const EntityId id : entity_object_list_ )
	{
		const core::ecs::Entity* entity = entity_manager_->find( id );
		const auto* state = entity ? entity->get_component< ecs::SimpleObjectComponent >() : nullptr;

		if ( state )
		{
			kinds[ id ] = state->kind;
		}
	}

	// 番号 → 名前（名前の順）
	std::map< EntityId, std::set< string_t > > names;

	for ( const auto& [ name, id ] : named_object_map_ )
	{
		names[ id ].insert( name );
	}

	std::vector< string_t > lines;

	for ( const auto& [ id, kind ] : kinds )
	{
		const GameObjectRef o = get_ref( id );
		const Vector l = o.get_location();

		char buffer[ 256 ];
		std::snprintf( buffer, sizeof( buffer ), "#%u %s 位置 ( %.3f, %.3f, %.3f ) 向き %.3f", static_cast< unsigned >( id ), kind.c_str(), l.x(), l.y(), l.z(), o.get_direction_degree() );

		string_t line = buffer;

		if ( auto i = names.find( id ); i != names.end() )
		{
			line += " 名前";

			for ( const auto& name : i->second )
			{
				line += " " + name;
			}
		}

		const core::ecs::Entity* entity = entity_manager_->find( id );

		if ( const auto* s = entity ? entity->get_component< ecs::SwitchComponent >() : nullptr )
		{
			// イベントの名前の順に、受け取り手の数
			std::map< string_t, size_t > counts;

			if ( const auto* a = entity->get_component< ecs::StageActionComponent >() )
			{
				for ( const auto& handler : a->handlers )
				{
					counts[ handler.event ]++;
				}
			}

			line += " スイッチ";

			for ( const auto& [ event_name, count ] : counts )
			{
				line += " " + event_name + "=" + std::to_string( count );
			}
		}

		lines.push_back( line );
	}

	return lines;
}

void ObjectFactory::restart()
{
	// 目標地点・向きを全部捨てる（以前の ActiveObjectManager::restart）
	ecs::move_to_target::clear_all( * entity_manager_ );

	// まだ行っていない音とステージの動きも捨てる
	ecs::sound_request::clear_all( * entity_manager_ );
	entity_manager_->for_each< ecs::StageActionComponent >( [] ( EntityId, ecs::StageActionComponent& c ) { c.requests.clear(); } );

	for ( const EntityId id : entity_object_list_ )
	{
		ecs::EntityObject object( entity_manager_->find( id ) );

		if ( object.is_valid() )
		{
			ecs::object_rules::restart( * object.get_entity() );
		}
	}
}

void ObjectFactory::clear()
{
	for ( const EntityId id : entity_object_list_ )
	{
		if ( entity_manager_->is_alive( id ) )
		{
			entity_manager_->destroy_entity( id );
		}
	}

	entity_object_list_.clear();
	named_object_map_.clear();
}

} // namespace blue_sky
