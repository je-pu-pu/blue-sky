#pragma once

#include <core/ecs/System.h>
#include <core/ecs/EntityIdOrderedList.h>
#include <blue_sky/ecs/component/TargetMoverComponent.h>
#include <blue_sky/ecs/EntityObject.h>

#include <optional>
#include <vector>

namespace blue_sky { struct GameObjectContext; }

namespace blue_sky::ecs
{

/**
 * 物体を目標地点・目標の向きへ動かす（着いたら止めて、一度だけ知らせる）
 *
 * 以前は ActiveObjectManager::update が 3 つの unordered_map（ActiveObject* が鍵）を回していた。
 * 今は目標を Entity の部品（TargetLocationComponent・TargetDirectionComponent）に持ち、ここが Entity の番号の順（作った順）に回す。
 * 対象は TargetMoverComponent を持つ Entity。毎フレーム回すのは、そのうち目標を持つものだけ。
 *
 * 目標を設定する・捨てるのは部品の付け外し（ecs::move_to_target）で、この System は呼ばない
 */
class MoveToTargetSystem : public core::ecs::System< TargetMoverComponent >
{
private:
	const GameObjectContext*	context_;	///< 時間（着いたかの判定に使う）

	/**
	 * 目標（地点か向き）を持つ対象の Entity の番号（小さい順 = 作った順）
	 *
	 * 毎フレーム回すのはこの一覧だけ。以前は目標を持たない物体も含めて対象を全部回し、1 つずつ部品を引いていた
	 * （1 万個で Debug 1.1 ms。目標を持つのはスイッチで動く壁などごく一部）。
	 * 目標の部品（TargetLocationComponent・TargetDirectionComponent）の付け外しを知らせてもらい（is_watched_component_type）、
	 * 付いたら足し、両方とも無くなったら外す。足すときはたいてい末尾に足すだけ、外すときは印を付けて次に読むときにまとめて詰める
	 */
	core::ecs::EntityIdOrderedList< core::ecs::EntityId >	target_id_list_;

	const std::vector< core::ecs::EntityId >& get_target_ids() const { return target_id_list_.get(); }

	/// id の Entity の部品（無い・消えた後なら nullptr）
	template< typename ComponentType >
	ComponentType* find_component( core::ecs::EntityId id ) const;

	/// id の物体の窓口（対象でない・消えた・位置の正が無いなら空）
	std::optional< EntityObject > find_object( core::ecs::EntityId id ) const;

	/// entity が目標の部品（地点か向き）を持っていれば、目標を持つ一覧に足す（対象でなければ足さない）
	void add_to_target_list_if_has_target( const core::ecs::Entity* entity );

	void update_target_location( core::ecs::EntityId id, float_t delta_time );
	void update_target_direction( core::ecs::EntityId id );

protected:
	void on_remove_entity( core::ecs::EntityId id, ComponentTuple& ) override { target_id_list_.erase( id ); }

	bool is_watched_component_type( core::ecs::ComponentTypeId type_id ) const override;
	void on_watched_component_changed( const core::ecs::Entity* entity, bool is_added ) override;

public:
	explicit MoveToTargetSystem( const GameObjectContext* context ) : context_( context ) { }

	void add_entity_component_if_all_components_ready( const core::ecs::Entity* entity ) override;

	/// 目標（地点か向き）を持つ対象の数（毎フレーム回す数。テスト用）
	std::size_t debug_target_count() const { return target_id_list_.size(); }

	/**
	 * 目標地点へ動かすか、着いたら止めて知らせる。決まった向き・物体の方向へ向きを近づける（毎フレーム）
	 *
	 * 着いた物体は、目標地点に置いて速度を 0 にし、目標地点の部品を外してから、着いた後の決まり（EntityObject::arrive_at_target_location）を一度だけ行う
	 */
	void update() override;
};

} // namespace blue_sky::ecs
