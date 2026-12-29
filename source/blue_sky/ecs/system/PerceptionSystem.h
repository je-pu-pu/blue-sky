#pragma once

#include <core/ecs/component/TransformComponent.h>
#include <blue_sky/ecs/component/PerceptionComponent.h>
#include <blue_sky/ecs/component/PerceivableComponent.h>
#include <core/ecs/System.h>

#include <vector>

namespace core::physics { class PhysicsManager; }

namespace blue_sky::ecs
{

using core::ecs::System;
using core::ecs::TransformComponent;

/**
 * 知覚 System（S2 知覚）。
 *
 * PerceptionComponent を持つ敵ごとに、知覚され得る対象（PerceivableComponent を持つ物）に対して
 * 「視界錐の内側か（幾何）」＋「遮蔽が無いか（物理レイ LOS・煙の球 = SmokeComponent を持つ物）」、または
 * 「対象の音が届くか（聴覚・全方位）」を判定し、結果を
 * PerceptionComponent に書き込む。判定の幾何本体は blue_sky::ai の純関数。
 *
 * AlertSystem より前に走らせる。
 */
class PerceptionSystem : public System< TransformComponent, PerceptionComponent >
{
public:
	/// physics_manager : 遮蔽のレイを飛ばす物理の世界（作り手が渡す。以前は core::Service から取っていた）
	explicit PerceptionSystem( core::physics::PhysicsManager* physics_manager ) : physics_manager_( physics_manager ) { }

	/// 対象と煙を頭で一度だけ集め、敵ごとに判定する
	void update() override;

private:
	core::physics::PhysicsManager* physics_manager_;

	/// 知覚され得る対象 1 つ
	struct Target
	{
		core::ecs::EntityId id;
		core::math::Vector position;
		const PerceivableComponent* perceivable;
	};

	/// 視線を遮る煙の球 1 つ
	struct Smoke
	{
		core::math::Vector center;
		float radius;
	};

	std::vector< Target > targets_;    ///< 作業用（毎フレーム作り直す。中身は使い回す）
	std::vector< Smoke >  smokes_;     ///< 同上

	/// 敵 1 体ぶんの判定
	void perceive( ComponentTuple& ) const;

}; // class PerceptionSystem

} // namespace blue_sky::ecs
