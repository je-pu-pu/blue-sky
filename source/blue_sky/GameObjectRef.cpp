#include "GameObjectRef.h"

#include <blue_sky/ecs/ObjectRules.h>
#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/DebugLog.h>
#include <blue_sky/graphics/ResourceLoader.h>
#include <blue_sky/graphics/Model.h>

#include <blue_sky/ecs/EntityObject.h>
#include <blue_sky/ecs/MoveToTarget.h>
#include <blue_sky/ecs/ObjectBody.h>
#include <blue_sky/ecs/component/AnimationComponent.h>
#include <blue_sky/ecs/component/ObjectRenderComponent.h>
#include <blue_sky/ecs/component/SimpleObjectComponent.h>
#include <blue_sky/ecs/component/StageActionComponent.h>
#include <blue_sky/ecs/component/SwitchComponent.h>
#include <blue_sky/ecs/component/FlickerComponent.h>
#include <blue_sky/ecs/component/GirlComponent.h>
#include <blue_sky/ecs/component/RobotBehaviorComponent.h>

#include <core/animation/AnimationPlayer.h>
#include <core/ecs/EntityManager.h>

#include <optional>
#include <sstream>
#include <string>

namespace blue_sky
{

GameObjectRef::GameObjectRef( EntityManager* entity_manager, graphics::ResourceLoader* resources, EntityId id )
	: entity_manager_( entity_manager )
	, resources_( resources )
	, id_( id )
{

}

core::ecs::Entity* GameObjectRef::find_entity() const
{
	return entity_manager_ ? entity_manager_->find( id_ ) : nullptr;
}

bool GameObjectRef::is_alive() const
{
	return find_entity() != nullptr;
}

void GameObjectRef::log_unsupported( const char* operation ) const
{
	const core::ecs::Entity* entity = find_entity();
	const auto* state = entity ? entity->get_component< ecs::SimpleObjectComponent >() : nullptr;

	debug_log( string_t( "[Object] この物体では " ) + operation + " はできません（種類 : " + ( state ? state->kind : string_t( "不明" ) ) + "）" );
}

core::physics::RigidBody* GameObjectRef::get_rigid_body() const
{
	return ecs::EntityObject( find_entity() ).get_rigid_body();
}

core::Vector GameObjectRef::get_location() const
{
	ecs::EntityObject object( find_entity() );

	return object.is_valid() ? object.get_location() : core::Vector::Zero;
}

void GameObjectRef::set_location( const core::Vector& location )
{
	ecs::EntityObject object( find_entity() );

	if ( object.is_valid() )
	{
		object.set_location( location );
	}
}

float_t GameObjectRef::get_direction_degree() const
{
	ecs::EntityObject object( find_entity() );

	return object.is_valid() ? object.get_direction_degree() : 0.f;
}

void GameObjectRef::set_direction_degree( float_t degree )
{
	ecs::EntityObject object( find_entity() );

	if ( object.is_valid() )
	{
		object.set_direction_degree( degree );
	}
}

core::Vector GameObjectRef::get_velocity() const
{
	ecs::EntityObject object( find_entity() );

	return object.is_valid() ? object.get_velocity() : core::Vector::Zero;
}

bool GameObjectRef::is_moving_to( const core::Vector& location ) const
{
	return ecs::object_body::is_moving_to( get_location(), get_velocity(), location );
}

void GameObjectRef::set_velocity( const core::Vector& velocity )
{
	ecs::EntityObject object( find_entity() );

	if ( object.is_valid() )
	{
		object.set_velocity( velocity );
	}
}

void GameObjectRef::set_start_location( float_t x, float_t y, float_t z )
{
	ecs::EntityObject object( find_entity() );

	if ( object.is_valid() )
	{
		object.set_start_location( core::Vector( x, y, z ) );
	}
}

void GameObjectRef::set_start_rotation( float_t x, float_t y, float_t z )
{
	ecs::EntityObject object( find_entity() );

	if ( object.is_valid() )
	{
		object.set_start_rotation( x, y, z );
	}
}

void GameObjectRef::set_start_direction_degree( float_t degree )
{
	ecs::EntityObject object( find_entity() );

	if ( object.is_valid() )
	{
		object.set_start_direction_degree( degree );
	}
}

namespace
{

/// ECS だけの物体の剛体（無ければ nullptr）
core::physics::RigidBody* find_rigid_body( core::ecs::Entity* entity )
{
	return ecs::EntityObject( entity ).get_rigid_body();
}

} // namespace

void GameObjectRef::set_mass( float_t mass )
{
	if ( core::physics::RigidBody* body = find_rigid_body( find_entity() ) )
	{
		ecs::object_body::set_mass( * body, mass );
	}
}

void GameObjectRef::set_gravity( const core::Vector& gravity )
{
	if ( core::physics::RigidBody* body = find_rigid_body( find_entity() ) )
	{
		ecs::object_body::set_gravity( * body, gravity );
	}
}

void GameObjectRef::set_friction( float_t friction )
{
	if ( core::physics::RigidBody* body = find_rigid_body( find_entity() ) )
	{
		ecs::object_body::set_friction( * body, friction );
	}
}

void GameObjectRef::set_angular_factor( const core::Vector& factor )
{
	if ( core::physics::RigidBody* body = find_rigid_body( find_entity() ) )
	{
		ecs::object_body::set_angular_factor( * body, factor );
	}
}

void GameObjectRef::set_kinematic( bool is_kinematic )
{
	if ( core::physics::RigidBody* body = find_rigid_body( find_entity() ) )
	{
		ecs::object_body::set_kinematic( * body, is_kinematic );
	}
}

void GameObjectRef::set_no_contact_response( bool is_no_contact_response )
{
	if ( core::physics::RigidBody* body = find_rigid_body( find_entity() ) )
	{
		ecs::object_body::set_no_contact_response( * body, is_no_contact_response );
	}
}

void GameObjectRef::set_flicker_scale( float_t scale )
{
	// ECS だけの物体は、ゆらぎの大きさの部品を持つもの（少女・敵）だけ
	core::ecs::Entity* entity = find_entity();

	if ( auto* flicker = entity ? entity->get_component< ecs::FlickerComponent >() : nullptr )
	{
		flicker->scale = scale;
		return;
	}

	log_unsupported( "ゆらぎの大きさの設定" );
}

void GameObjectRef::play_animation( const char_t* name, bool force, bool loop )
{
	core::ecs::Entity* entity = find_entity();

	if ( auto* animation = entity ? entity->get_component< ecs::AnimationComponent >() : nullptr )
	{
		animation->player->play( name, force, loop );
	}
}

void GameObjectRef::set_animation_speed( float_t speed )
{
	core::ecs::Entity* entity = find_entity();

	if ( auto* animation = entity ? entity->get_component< ecs::AnimationComponent >() : nullptr )
	{
		animation->player->set_speed( speed );
	}
}

void GameObjectRef::action( const string_t& action )
{
	core::ecs::Entity* entity = find_entity();

	if ( ! entity )
	{
		return;
	}

	// スイッチ（以前の BaseSwitch::action。この 3 つだけを受け付け、イベントは呼ばない）
	if ( auto* s = entity->get_component< ecs::SwitchComponent >() )
	{
		using Request = ecs::SwitchComponent::Request;

		if ( action == "turn-on" )
		{
			s->requests.push_back( Request::TURN_ON );
		}
		else if ( action == "turn-off" )
		{
			s->requests.push_back( Request::TURN_OFF );
		}
		else if ( action == "break" )
		{
			s->requests.push_back( Request::BREAK );
		}
		else
		{
			log_unsupported( ( "アクション \"" + action + "\"" ).c_str() );
		}

		return;
	}

	// 種類ごとのアクション（以前の Girl::action の "float"、Robot::action の "rotation"・"patrol"・"float"）。状態を書くだけで、動かすのはそれぞれの System
	if ( auto* girl = entity->get_component< ecs::GirlComponent >(); girl && action == "float" )
	{
		girl->mode = ecs::GirlComponent::Mode::FLOAT;
		return;
	}

	if ( auto* robot = entity->get_component< ecs::RobotBehaviorComponent >() )
	{
		using Mode = ecs::RobotBehaviorComponent::Mode;

		if ( const auto mode = action == "rotation" ? std::optional( Mode::ROTATION ) : action == "patrol" ? std::optional( Mode::PATROL ) : action == "float" ? std::optional( Mode::FLOAT ) : std::nullopt )
		{
			robot->mode = * mode;
			robot->is_shutdown_requested = false;
			return;
		}
	}

	// 以前の ActiveObject::action と同じ中身
	auto* animation = entity->get_component< ecs::AnimationComponent >();

	if ( action == "break_animation 1" && animation )
	{
		animation->player->set_broken( true );
		return;
	}

	if ( action == "break_animation 0" && animation )
	{
		animation->player->set_broken( false );
		return;
	}

	std::stringstream ss;
	ss << action;

	string_t command;
	ss >> command;

	if ( command == "set_visible" )
	{
		bool model = true, line = true;
		ss >> model >> line;

		ecs::EntityObject( entity ).set_visible( model, line );
		return;
	}

	log_unsupported( ( "アクション \"" + action + "\"" ).c_str() );
}

void GameObjectRef::kill()
{
	if ( core::ecs::Entity* entity = find_entity() )
	{
		ecs::object_rules::kill( * entity );
	}
}

void GameObjectRef::restart()
{
	ecs::EntityObject object( find_entity() );

	if ( object.is_valid() )
	{
		ecs::object_rules::restart( * object.get_entity() );
	}
}

GameObjectRef::Model* GameObjectRef::get_model() const
{
	core::ecs::Entity* entity = find_entity();
	const auto* render = entity ? entity->get_component< ecs::ObjectRenderComponent >() : nullptr;

	return render && resources_ ? resources_->resolve_model( render->model ) : nullptr;
}

void GameObjectRef::set_model( Model* model )
{
	core::ecs::Entity* entity = find_entity();
	auto* render = entity ? entity->get_component< ecs::ObjectRenderComponent >() : nullptr;

	if ( ! render || ! resources_ )
	{
		log_unsupported( "モデルの設定" );
		return;
	}

	// 以前の ActiveObject::set_model・setup_animation_player と同じ中身
	render->model = resources_->get_model_handle( model );

	if ( model && render->model.is_null() )
	{
		// GraphicsManager が管理していないモデルはハンドルにできず、描けない
		debug_log( "[Object] GraphicsManager が管理していないモデルは使えません（描きません）" );
	}

	if ( model && model->get_skinning_animation_set() && ! entity->get_component< ecs::AnimationComponent >() )
	{
		auto* animation = entity->add_component< ecs::AnimationComponent >();
		animation->player = std::make_unique< core::animation::AnimationPlayer >( model->get_skinning_animation_set() );
		render->bone_constant_buffer = resources_->create_constant_buffer( sizeof( core::BoneConstantBufferData ), core::BoneConstantBuffer::SLOT, core::graphics::ConstantBufferUsage::DYNAMIC );	// 毎フレーム書き換える
	}
}

bool GameObjectRef::make_model_unique()
{
	Model* model = get_model();

	if ( ! model || ! resources_ )
	{
		return false;
	}

	set_model( resources_->clone_model_with_shaders( model ) );

	return true;
}

void GameObjectRef::add_event_handler( const stage::EventHandlerDesc& handler )
{
	// スイッチ（以前の BaseSwitch::add_event_handler）
	core::ecs::Entity* entity = find_entity();

	if ( auto* s = entity ? entity->get_component< ecs::StageActionComponent >() : nullptr )
	{
		s->handlers.push_back( handler );
		return;
	}

	log_unsupported( ( string_t( "イベント \"" ) + handler.event + "\" の受け取り" ).c_str() );
}

void GameObjectRef::set_target_location( const core::Vector& location, float_t speed )
{
	if ( ! ecs::move_to_target::set_location( find_entity(), location, speed ) )
	{
		debug_log( "[Object] 目標地点を設定できません（物体の Entity が無い。片付けた後）" );
		return;
	}

	const core::Vector from = get_location();
	debug_log( "[Object] 目標地点へ動かします ( " + std::to_string( from.x() ) + ", " + std::to_string( from.y() ) + ", " + std::to_string( from.z() ) + " ) → ( "
		+ std::to_string( location.x() ) + ", " + std::to_string( location.y() ) + ", " + std::to_string( location.z() ) + " ) 速さ " + std::to_string( speed ) );
}

void GameObjectRef::set_target_direction( float_t degree, float_t speed )
{
	if ( ! ecs::move_to_target::set_direction( find_entity(), degree, speed ) )
	{
		debug_log( "[Object] 目標の向きを設定できません（物体の Entity が無い）" );
	}
}

void GameObjectRef::set_target_direction_to( const GameObjectRef& target, float_t speed )
{
	if ( ! target.is_alive() || ! ecs::move_to_target::set_direction_to_entity( find_entity(), target.get_entity_id(), speed ) )
	{
		debug_log( "[Object] 向く先の物体を設定できません（物体の Entity が無い）" );
	}
}

} // namespace blue_sky
