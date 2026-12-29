#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

#include <vector>
#include <optional>
#include <cstdint>
#include <cstddef>

namespace core::nav { class NavMesh; }

namespace blue_sky::ecs
{

/**
 * 敵のパトロール コンポーネント。
 *
 * ウェイポイント列を巡回する。navmesh があれば経路をたどり、無ければ平面をまっすぐ進む。
 * 警戒 System が捜索/警報にした場合は、パトロール System が最終視認地点へ向かう
 * 挙動に切り替える（移動ロジックは PatrolSystem 側）。
 */
struct PatrolComponent : public core::ecs::Component
{
	/// 巡回するウェイポイント（ワールド座標。XZ 平面で扱う）
	std::vector< core::math::Vector > waypoints;

	/// 歩ける面。nullptr なら経路を使わない（持ち主はシーン。物より長く生きること）
	const core::nav::NavMesh* navmesh = nullptr;

	/// 現在の目標ウェイポイントの添字
	std::size_t current = 0;

	/// true なら PatrolSystem は動かさない（屋根の見張りなど、動きをゲーム側が決めるもの）
	bool is_stationed = false;

	/// 移動速度 (m/s)
	float move_speed = 2.f;

	/// 向きの補間速度 (rad/s)。進行方向へなめらかに向き直る。
	float turn_speed = 3.f;

	/// ウェイポイント到達とみなす半径 (m)
	float arrive_radius = 0.5f;

	/// 各ウェイポイントでの待機時間 (s)
	float wait_time = 1.f;

	/// 待機の残り時間 (s)
	float wait_timer = 0.f;

	// --- 足元に床があるところだけを歩き、跳ぶ・落ちるもの（追いかけっこ。ほかのステージは使わない） ---

	/// true なら、経路から外れて歩かず、板や階段の渡り口へ正確に乗ってから渡る
	bool keeps_to_path = false;

	/// オフメッシュ接続の渡り方
	struct Crossing
	{
		core::math::Vector a, b;                    ///< 両端
		bool is_jump = false;                       ///< 歩いて渡らず、弧を描いて跳ぶ・飛び降りる
		std::optional< core::math::Vector > via;    ///< 歩いて渡る途中で通る点（階段の最上段から、屋根へ折れる所 など）
	};
	std::vector< Crossing > crossings;
	std::size_t passed_via = SIZE_MAX;              ///< via を通り終えた、path の点の番号

	core::math::Vector jump_from, jump_to;          ///< いま跳んでいる弧の両端
	float jump_timer = -1.f;                        ///< 跳びはじめてからの時間 (s)。負なら跳んでいない
	bool  is_falling = false;                       ///< 足場を失って落ちている間は歩かない（落とすのはゲーム側）

	/// true なら、いまはゲーム側が直に動かしている（歩ける面の外にいる相手の、すぐそばまで寄るとき）
	bool is_led = false;

	bool is_airborne() const { return is_falling || jump_timer >= 0.f; }

	// --- navmesh 経路追従のキャッシュ（PatrolSystem が管理） ---
	std::vector< core::math::Vector >  path;        ///< 現在たどっている navmesh 経路
	std::vector< unsigned char >       path_flags;  ///< 各点の Detour straight-path フラグ（オフメッシュ判定用）
	std::size_t current_path_point = 0;             ///< path 内の次の目標点の添字
	core::math::Vector path_goal;                   ///< この path を計算したときの最終ゴール

}; // struct PatrolComponent

} // namespace blue_sky::ecs
