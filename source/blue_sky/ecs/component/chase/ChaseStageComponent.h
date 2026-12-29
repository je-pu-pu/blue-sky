#pragma once

#include <Scene/ChaseStageLayout.h>

#include <blue_sky/ecs/component/PatrolComponent.h>

#include <core/ecs/Component.h>
#include <core/ecs/type.h>
#include <core/math/Vector.h>
#include <core/type.h>

#include <vector>

namespace core::nav { class NavMesh; }

namespace blue_sky::ecs
{

/// 追いかけっこのステージの配置（始まった後は変わらない）
struct ChaseStageComponent : public core::ecs::Component
{
	float escape_half = 13.8f;							///< ここより外へ出たら逃げ切り
	float gate_time = 8.f;								///< 警報で門が閉まっている時間 (s)
	float alarm_radius = 0.f;							///< 警報や「見つけた！」の声が、ほかの敵に届く距離 (m)。0 なら全員に届く
	string_t goal;										///< 品物のある所（画面の文に使う）

	/// p の警報や声が、q にいる敵に届くか
	bool is_alarm_heard( const core::math::Vector& p, const core::math::Vector& q ) const { return alarm_radius <= 0.f || ( p - q ).length() < alarm_radius; }

	// 開始の位置と向き
	core::math::Vector spawn;
	float spawn_yaw = 0.f, spawn_pitch = 0.f;

	// 登場するもの
	core::ecs::EntityId player_id = 0;
	std::vector< core::ecs::EntityId > enemies;			

	// 品物・仕掛け・門
	core::ecs::EntityId item_id = 0;
	core::math::Vector item_position;					///< 品物の中心
	core::math::Vector item_scale;
	std::vector< chase_stage::Trap > traps;
	std::vector< core::ecs::EntityId > trap_marks;		///< 仕掛けの見た目
	std::vector< core::math::Vector > trap_mark_positions;	///< その底の中心（trap_marks と同順）
	std::vector< core::ecs::EntityId > cans;			///< 拾って投げられる空き缶
	std::vector< core::ecs::EntityId > stones;			///< 落ちている石（ひと山ずつ）
	core::ecs::EntityId smoke_id = 0;					///< 視線を遮る煙の球（使わないときは地下に置く）
	std::vector< core::ecs::EntityId > gate_doors;
	std::vector< core::math::Vector > gate_door_positions;	///< 閉じたときの底の中心（gate_doors と同順）
	std::vector< float > gate_door_heights;				///< 開くときに上がる高さ（同上）

	// 見せ直すときの、自分の姿
	struct FigurePart { core::ecs::EntityId entity_id; core::math::Vector offset, size; };
	std::vector< FigurePart > figure;

	// 地形
	const core::nav::NavMesh* navmesh = nullptr;		///< 歩ける面（持ち主はシーン）
	std::vector< chase_stage::Plank > planks;
	std::vector< chase_stage::Rect > noisy_floors;
	std::vector< chase_stage::Rect > stairs;
	std::vector< chase_stage::Beam > iron_floors;		///< 鉄の橋
	std::vector< chase_stage::Zipline > ziplines;
	std::vector< core::ecs::EntityId > zipline_handles;	///< その取っ手（ziplines と同順）
	std::vector< chase_stage::Hideout > hideouts;
	std::vector< std::size_t > hideout_interiors;		///< 隠れ場所ごとの、中から見た形の番号（同じ形は使い回す）
	std::vector< chase_stage::Beam > beams;				///< 高い所の、細い渡り道
	std::vector< core::ecs::EntityId > beam_ids;		///< その見た目（beams と同順）
	std::vector< PatrolComponent::Crossing > crossings;	///< 階段・板・飛び降りる所の渡り方

	// 敵が回る所・見る所
	std::vector< core::math::Vector > lookouts;			///< 屋根の上を探すときに立つ所の候補
	std::vector< core::math::Vector > roof_lookouts;
};

} // namespace blue_sky::ecs
