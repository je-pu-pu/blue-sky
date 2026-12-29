#pragma once

#include <core/ecs/component/TransformComponent.h>
#include <blue_sky/ecs/component/PatrolComponent.h>
#include <blue_sky/ecs/component/AlertComponent.h>
#include <blue_sky/ecs/component/PerceptionComponent.h>
#include <core/ecs/System.h>

namespace core { class TimeManager; }
namespace core::nav { class NavMesh; }

namespace blue_sky::ecs
{

using core::ecs::System;
using core::ecs::TransformComponent;

/**
 * パトロール／捜索移動 System。
 *
 * 警戒状態に応じて敵の移動先を切り替える:
 *  - 無警戒: ウェイポイントを巡回（到達で待機→次へ）
 *  - 不審  : その場で最終視認方向を向く（移動しない）
 *  - 捜索/警報: 最終視認地点へ向かって移動する
 *
 * 歩ける面（NavMesh）を渡せば経路（Detour）をたどり、無ければ XZ 平面の直線移動。高さは維持する。
 * AlertSystem より後に走らせる。
 */
class PatrolSystem : public System< TransformComponent, PatrolComponent, AlertComponent, PerceptionComponent >
{
public:
	/// time_manager : 経過時間　navmesh : 歩ける面（作り手が持つ。無ければ平面をまっすぐ進む）
	explicit PatrolSystem( const core::TimeManager* time_manager, const core::nav::NavMesh* navmesh = nullptr ) : time_manager_( time_manager ), navmesh_( navmesh ) { }

	void update() override;

private:
	/// 対象 1 つぶん（update() が対象ごとに呼ぶ。仮想関数ではないので、ループの中にインライン化できる）
	void update_entity( ComponentTuple& ) const;

private:
	const core::TimeManager* time_manager_;
	const core::nav::NavMesh* navmesh_;

}; // class PatrolSystem

} // namespace blue_sky::ecs
