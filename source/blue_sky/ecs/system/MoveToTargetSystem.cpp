#include "MoveToTargetSystem.h"

#include <GameObject/GameObjectContext.h>

#include <blue_sky/ecs/ObjectRules.h>
#include <blue_sky/ecs/component/TargetLocationComponent.h>
#include <blue_sky/ecs/component/TargetDirectionComponent.h>
#include <blue_sky/ecs/EntityObject.h>
#include <blue_sky/ecs/MoveToTarget.h>
#include <blue_sky/DebugLog.h>

#include <core/ecs/EntityManager.h>

#include <algorithm>
#include <optional>
#include <string>

namespace blue_sky::ecs
{

void MoveToTargetSystem::add_entity_component_if_all_components_ready( const core::ecs::Entity* entity )
{
	System::add_entity_component_if_all_components_ready( entity );

	// 目標を先に付けてから窓口を付けた Entity・System を後から足したときの Entity も、目標を持っていれば回す
	add_to_target_list_if_has_target( entity );
}

void MoveToTargetSystem::add_to_target_list_if_has_target( const core::ecs::Entity* entity )
{
	const auto id = static_cast< core::ecs::EntityId >( entity->get_id() );

	if ( ! entity->get_component< TargetMoverComponent >() )
	{
		return;
	}

	if ( entity->get_component< TargetLocationComponent >() || entity->get_component< TargetDirectionComponent >() )
	{
		target_id_list_.insert( id );		// 番号は増える一方なので、たいていは末尾に足すだけ。既にあれば何もしない
	}
}

bool MoveToTargetSystem::is_watched_component_type( core::ecs::ComponentTypeId type_id ) const
{
	return type_id == core::ecs::get_component_type_id< TargetLocationComponent >() || type_id == core::ecs::get_component_type_id< TargetDirectionComponent >();
}

void MoveToTargetSystem::on_watched_component_changed( const core::ecs::Entity* entity, bool is_added )
{
	if ( is_added )
	{
		add_to_target_list_if_has_target( entity );
		return;
	}

	// 外れる部品はまだ付いている（どちらが外れるかは分からない）。目標の部品が 1 つしか無ければ、それが外れて目標が無くなる
	const int target_count = ( entity->get_component< TargetLocationComponent >() ? 1 : 0 ) + ( entity->get_component< TargetDirectionComponent >() ? 1 : 0 );

	if ( target_count <= 1 )
	{
		target_id_list_.erase( static_cast< core::ecs::EntityId >( entity->get_id() ) );
	}
}

template< typename ComponentType >
ComponentType* MoveToTargetSystem::find_component( core::ecs::EntityId id ) const
{
	if ( ! get_entity_manager() )
	{
		return nullptr;
	}

	core::ecs::Entity* entity = get_entity_manager()->find( id );

	return entity ? entity->get_component< ComponentType >() : nullptr;
}

std::optional< EntityObject > MoveToTargetSystem::find_object( core::ecs::EntityId id ) const
{
	if ( ! find_component< TargetMoverComponent >( id ) )
	{
		return std::nullopt;
	}

	const EntityObject object( get_entity_manager()->find( id ) );

	return object.is_valid() ? std::optional< EntityObject >( object ) : std::nullopt;
}

void MoveToTargetSystem::update()
{
	const float_t delta_time = context_->get_delta_time();

	// 目標を持つものだけを回す。着くと目標の部品が外れて一覧が変わるので、
	// 番号の一覧を写してから回し、部品は 1 つずつ引き直す
	if ( target_id_list_.size() == 0 )
	{
		return;
	}

	const std::vector< core::ecs::EntityId > ids = get_target_ids();

	// 以前と同じ順に、目標地点 → 向き の順で回す
	for ( const auto id : ids )
	{
		update_target_location( id, delta_time );
	}

	for ( const auto id : ids )
	{
		update_target_direction( id );
	}
}

void MoveToTargetSystem::update_target_location( core::ecs::EntityId id, float_t delta_time )
{
	auto* target = find_component< TargetLocationComponent >( id );

	if ( ! target )
	{
		return;
	}

	std::optional< EntityObject > object = find_object( id );

	if ( ! object )
	{
		return;
	}

	const core::Vector location = target->location;
	const float_t speed = target->speed;

	if ( ! move_to_target::is_location_reached( ( location - object->get_location() ).length(), speed, delta_time ) )
	{
		object->update_velocity_by_target_location( location, speed );
		return;
	}

	// 目標の位置に合わせて止める
	// （以前は 0.1 未満に入ったときだけ着いたことにしていて、速いとき・フレームが長いときは目標の周りを行ったり来たりして着かないことがあった。
	// 着いた後も最後の速度が残り、着いたときの処理を持たない物体（壁・プレイヤー）は動き続けていた）
	object->stop_at_target_location( location );

	get_entity_manager()->remove_component< TargetLocationComponent >( get_entity_manager()->find( id ) );

	object_rules::arrive_at_target( * object->get_entity() );

	debug_log( "[Object] 目標地点に着きました ( " + std::to_string( location.x() ) + ", " + std::to_string( location.y() ) + ", " + std::to_string( location.z() ) + " )" );
}

void MoveToTargetSystem::update_target_direction( core::ecs::EntityId id )
{
	auto* direction = find_component< TargetDirectionComponent >( id );

	if ( ! direction )
	{
		return;
	}

	std::optional< EntityObject > object = find_object( id );

	if ( ! object )
	{
		return;
	}

	if ( ! direction->is_entity_target )
	{
		object->chase_direction_degree( direction->degree, direction->speed );
		return;
	}

	const std::optional< EntityObject > target = find_object( direction->target_entity );

	if ( ! target )
	{
		// 向く先の物体が消えた。目標を捨てる（以前は消えた物体を指したままになり得た）
		get_entity_manager()->remove_component< TargetDirectionComponent >( get_entity_manager()->find( id ) );
		return;
	}

	object->chase_direction_to( target->get_location(), direction->speed );
}

} // namespace blue_sky::ecs
