#include "PatrolSystem.h"

#include <blue_sky/ai/EnemyPerception.h>
#include <blue_sky/ai/JumpArc.h>

#include <core/TimeManager.h>
#include <core/math/Quaternion.h>
#include <core/nav/NavMesh.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace blue_sky::ecs
{

namespace
{

using core::math::Vector;
using core::math::Quaternion;

constexpr float PI  = 3.14159265f;
constexpr float TAU = 6.28318531f;

/// transform の向き(yaw)を goal 方向へ turn_speed でなめらかに補間する（水平のみ）。
void face_toward( TransformComponent* transform, const Vector& goal, float turn_speed, float dt )
{
	Vector to = goal - transform->transform.get_position();
	to.set_y( 0.f );
	if ( to.length() < 1e-3f )
	{
		return;
	}

	// 前方 +Z 基準の目標 yaw（FpsPlayer と同じ規約: forward = (sin yaw, 0, cos yaw)）
	const float target_yaw = std::atan2( to.x(), to.z() );

	float yaw = 0.f, pitch = 0.f, roll = 0.f;
	transform->transform.get_rotation().get_yaw_pitch_roll( yaw, pitch, roll );

	// 最短角へ補間
	float delta = target_yaw - yaw;
	while ( delta >  PI ) { delta -= TAU; }
	while ( delta < -PI ) { delta += TAU; }

	const float max_step = turn_speed * dt;
	yaw += std::clamp( delta, -max_step, max_step );

	Quaternion q;
	q.set_yaw_pitch_roll( yaw, 0.f, 0.f );
	transform->transform.set_rotation( q );
}

/// 跳んでいる間 : 状態が変わっても、着地するまで弧の上を進む
void advance_jump( TransformComponent* transform, PatrolComponent* patrol, float dt )
{
	patrol->jump_timer += dt;
	transform->transform.set_position( ai::jump_arc::position( patrol->jump_from, patrol->jump_to, patrol->jump_timer ) );
	face_toward( transform, patrol->jump_to, 8.f, dt );
	if ( patrol->jump_timer >= ai::jump_arc::duration( patrol->jump_from, patrol->jump_to ) )
	{
		patrol->jump_timer = -1.f;
		patrol->path.clear();
	}
}

/// 警戒状態で決まる目標地点（無ければ動かない）
std::optional< Vector > choose_goal( ai::AlertState state, const PatrolComponent& patrol, const PerceptionComponent& perception )
{
	switch ( state )
	{
	case ai::AlertState::Alarmed:
	case ai::AlertState::Searching:
		// 最終視認地点へ移動して探す
		if ( perception.has_last_seen )
		{
			return perception.last_seen_position;
		}
		break;

	case ai::AlertState::Suspicious:
		break;    // その場で向くだけ（update_entity）

	case ai::AlertState::Unaware:
	default:
		// ウェイポイント巡回
		if ( ! patrol.waypoints.empty() )
		{
			return patrol.waypoints[ patrol.current % patrol.waypoints.size() ];
		}
		break;
	}

	return std::nullopt;
}

/// 次に向かう点
struct Step
{
	Vector target;
	bool is_on_link = false;    ///< オフメッシュ接続（階段/ジャンプ）を横断中か
};

/// 歩ける面の経路をたどって、次に向かう点を決める。たどる経路が無ければ std::nullopt（動かない）
std::optional< Step > follow_path( const core::nav::NavMesh& navmesh, PatrolComponent* patrol, const Vector& pos, const Vector& goal )
{
	Step step { goal };

	// いまリンク横断中（直前の経路点がオフメッシュ入口）か。
	// 橋/階段リンクの上は navmesh 外なので、そこで find_path すると最寄りポリゴンが
	// 見つからず失敗し、非リンク分岐で歩行面が無く縁停止して動けなくなる。
	// → 横断中はゴールが変わっても経路を張り直さず、渡り切ってから再探索する。
	bool mid_link = false;
	if ( ! patrol->path.empty() && patrol->current_path_point >= 1
	     && patrol->current_path_point < patrol->path.size()
	     && ( patrol->current_path_point - 1 ) < patrol->path_flags.size() )
	{
		mid_link = ( patrol->path_flags[ patrol->current_path_point - 1 ]
		             & core::nav::NavMesh::off_mesh_connection_flag() ) != 0;
	}

	// ゴールが大きく動いた or 経路が無ければ張り直す（リンク横断中を除く）
	Vector goal_delta = goal - patrol->path_goal;
	goal_delta.set_y( 0.f );
	// 経路を歩き終えているのに目標が少しずれているときも張り直す（そのままだと、手前で止まり続ける）
	const bool is_ended = patrol->keeps_to_path && patrol->current_path_point >= patrol->path.size() && goal_delta.length() > 0.1f;
	if ( ! mid_link && ( patrol->path.empty() || goal_delta.length() > 1.0f || is_ended ) )
	{
		navmesh.find_path( pos, goal, patrol->path, & patrol->path_flags );
		patrol->current_path_point = 0;
		patrol->path_goal = goal;
		patrol->passed_via = SIZE_MAX;
	}

	// 到達した経路点をスキップして、次の点を目標にする
	const std::size_t first_point = patrol->current_path_point;
	while ( patrol->current_path_point < patrol->path.size() )
	{
		Vector d = patrol->path[ patrol->current_path_point ] - pos;
		d.set_y( 0.f );
		// 板や階段の渡り口には、正確に乗る（手前で曲がると、板の横の宙を歩いてしまう）
		const std::size_t point = patrol->current_path_point;
		const bool is_link_entry = patrol->keeps_to_path && point < patrol->path_flags.size() && ( patrol->path_flags[ point ] & core::nav::NavMesh::off_mesh_connection_flag() );
		const bool is_link_exit = patrol->keeps_to_path && mid_link && point == first_point;
		if ( d.length() <= ( is_link_entry || is_link_exit ? 0.08f : 0.6f ) ) { ++patrol->current_path_point; }
		else { break; }
	}
	if ( patrol->current_path_point < patrol->path.size() )
	{
		step.target = patrol->path[ patrol->current_path_point ];

		// 直前の経路点がオフメッシュ入口フラグを持つなら、今の区間はリンク横断。
		const std::size_t prev = patrol->current_path_point - 1;
		if ( patrol->current_path_point >= 1 && prev < patrol->path_flags.size() )
		{
			step.is_on_link = ( patrol->path_flags[ prev ] & core::nav::NavMesh::off_mesh_connection_flag() ) != 0;
		}
	}
	else if ( patrol->keeps_to_path )
	{
		// 目標が屋根の外などにあっても、経路の終わりより先へは歩かない
		if ( patrol->path.empty() ) { return std::nullopt; }
		step.target = patrol->path.back();
	}

	return step;
}

/// 巡回の点に着いている間 : 少し待って、次の点へ
void wait_at_waypoint( PatrolComponent* patrol, float dt )
{
	if ( ! patrol->waypoints.empty() )
	{
		patrol->wait_timer -= dt;
		if ( patrol->wait_timer <= 0.f )
		{
			patrol->current    = ( patrol->current + 1 ) % patrol->waypoints.size();
			patrol->wait_timer = patrol->wait_time;
			patrol->path.clear();   // 次のウェイポイントへ経路を張り直す
		}
	}
}

/// リンク（階段・板・跳び移る所）を渡る
void cross_link( TransformComponent* transform, PatrolComponent* patrol, const Vector& pos, Vector move_target, float dt )
{
	const Vector entry = patrol->path[ patrol->current_path_point - 1 ];
	for ( const auto& crossing : patrol->crossings )
	{
		auto is_near = [] ( const Vector& p, const Vector& q ) { return ( p - q ).length() < 0.5f; };
		const bool is_forward = is_near( entry, crossing.a ) && is_near( move_target, crossing.b );
		if ( ! is_forward && ! ( is_near( entry, crossing.b ) && is_near( move_target, crossing.a ) ) ) { continue; }

		if ( crossing.is_jump )
		{
			if ( patrol->move_speed <= 0.f ) { return; }    // 撃つ・立ち止まる間は、跳ばずに待つ

			patrol->jump_from = pos;
			patrol->jump_to = is_forward ? crossing.b : crossing.a;    // 歩く面は床より少し高いので、配置に書いた床の高さへ下りる
			patrol->jump_timer = 0.f;
			return;
		}

		if ( crossing.via && patrol->passed_via != patrol->current_path_point )
		{
			const Vector to_via = * crossing.via - pos;
			if ( std::hypot( to_via.x(), to_via.z() ) < 0.08f ) { patrol->passed_via = patrol->current_path_point; }
			else { move_target = * crossing.via; }
		}
		break;
	}

	// --- リンク横断（階段/ジャンプ）: 歩行面スナップせず move_target へ 3D 直進 ---
	// リンクの下には地面 navmesh があるため、スナップすると地面に張り付いて登れない。
	// 入口→出口を 3D で直進し、階段を上る/下りるように高さも変える。
	const Vector to3 = move_target - pos;
	const float  d3  = to3.length();
	if ( d3 > 1e-3f )
	{
		const Vector new_pos = pos + ( to3 / d3 ) * std::min( patrol->move_speed * dt, d3 );
		transform->transform.set_position( new_pos );
		face_toward( transform, move_target, patrol->turn_speed, dt );
	}
}

/// 歩く
void walk_to( TransformComponent* transform, const PatrolComponent* patrol, const core::nav::NavMesh* navmesh, const Vector& pos, const Vector& move_target, float dt )
{
	// --- move_target へ XZ 移動し、y は足元の歩行面へスナップする ---
	// キネマティック（重力なし）だが常に歩行面へ張り付くので、空中を滑降できない。
	Vector to = move_target - pos;
	to.set_y( 0.f );
	const float dist = to.length();
	if ( dist > 1e-3f )
	{
		const Vector dir  = to / dist;
		const float  step = patrol->move_speed * dt;
		Vector new_pos = pos + dir * std::min( step, dist );

		if ( navmesh && navmesh->is_built() )
		{
			// 進む先に歩行面があるときだけ移動し、その高さへスナップする。
			// 面が無い＝崖/縁（例: 追跡でプレイヤーが navmesh 外にいて経路が張れず直進する場合）。
			// 踏み外して空中を滑空しないよう、縁では止まる（向きだけ合わせる）。
			float ground_y = pos.y();
			if ( navmesh->sample_height( new_pos, ground_y ) )
			{
				new_pos.set_y( ground_y );
				transform->transform.set_position( new_pos );
			}
		}
		else
		{
			new_pos.set_y( pos.y() );   // navmesh 無し（平面）: そのまま移動
			transform->transform.set_position( new_pos );
		}

		face_toward( transform, move_target, patrol->turn_speed, dt );
	}
}

} // namespace

void PatrolSystem::update()
{
	for_each( [ this ] ( ComponentTuple& t ) { update_entity( t ); } );
}

void PatrolSystem::update_entity( ComponentTuple& tuple ) const
{
	auto* transform  = std::get< TransformComponent* >( tuple );
	auto* patrol     = std::get< PatrolComponent* >( tuple );
	auto* alert      = std::get< AlertComponent* >( tuple );
	auto* perception = std::get< PerceptionComponent* >( tuple );

	if ( patrol->jump_timer >= 0.f )
	{
		advance_jump( transform, patrol, time_manager_->get_delta_time() );
		return;
	}

	// 落ちている間・無力化中は動かない。持ち場にいるものと導かれているものは、ゲーム側が動かす
	if ( patrol->is_falling || patrol->is_led || perception->downed || patrol->is_stationed )
	{
		return;
	}

	const float dt = time_manager_->get_delta_time();

	if ( alert->state == ai::AlertState::Suspicious )
	{
		// その場で最終視認方向を向くだけ（移動しない）
		if ( perception->has_last_seen )
		{
			face_toward( transform, perception->last_seen_position, patrol->turn_speed, dt );
		}
		return;
	}

	const std::optional< Vector > goal = choose_goal( alert->state, * patrol, * perception );

	if ( ! goal )
	{
		return;
	}

	const Vector pos = transform->transform.get_position();

	// 歩ける面があれば経路をたどり、無ければ目標へまっすぐ
	const std::optional< Step > step = navmesh_ && navmesh_->is_built() ? follow_path( * navmesh_, patrol, pos, * goal ) : Step { * goal };

	if ( ! step )
	{
		return;
	}

	Vector to_goal = * goal - pos;
	to_goal.set_y( 0.f );

	if ( alert->state == ai::AlertState::Unaware && to_goal.length() <= patrol->arrive_radius )
	{
		wait_at_waypoint( patrol, dt );
	}
	else if ( step->is_on_link )
	{
		cross_link( transform, patrol, pos, step->target, dt );
	}
	else
	{
		walk_to( transform, patrol, navmesh_, pos, step->target, dt );
	}
}

} // namespace blue_sky::ecs
