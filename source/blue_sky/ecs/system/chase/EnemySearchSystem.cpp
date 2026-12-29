#include "EnemySearchSystem.h"

#include <Scene/ChaseStageLayout.h>
#include <blue_sky/ai/EnemyPerception.h>

#include <core/TimeManager.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>
#include <core/nav/NavMesh.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void EnemySearchSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found || ! found->is_playing() ) { return; }
	auto& game = * found;
	auto& enemies = game.enemies;

	for ( auto& enemy : enemies ) { update_enemy( game, enemy ); }
}

void EnemySearchSystem::update_enemy( chase::Game& game, chase::Enemy& enemy ) const
{
	if ( enemy.perception.downed ) { return; }

	search( game, enemy );
	watch_item( game, enemy );
}

void EnemySearchSystem::search( chase::Game& game, chase::Enemy& enemy ) const
{
	const float dt = time_manager_->get_delta_time();
	const Vector pos = enemy.transform.transform.get_position();
	const bool is_searching = enemy.alert.state == ai::AlertState::Searching || enemy.alert.state == ai::AlertState::Alarmed;

	// 最後に見た所まで、歩いて行けるか（屋根へは、外階段か板から上がる）
	const bool knows = enemy.pursuit.since_detected < 100.f;
	if ( is_searching && knows && ( enemy.pursuit.known_position - enemy.pursuit.reach_position ).length() > 1.f )
	{
		enemy.pursuit.reach_position = enemy.pursuit.known_position;
		enemy.pursuit.climb_goal = find_climb_goal( game, enemy, enemy.pursuit.known_position );
		enemy.pursuit.is_reachable = can_reach( game, enemy, enemy.pursuit.climb_goal.value_or( enemy.pursuit.known_position ) );
	}

	// 屋根にいると知ったら、上がってくる。上がれない屋根なら、そこが見える所へ回って撃つ
	const bool is_on_roof = enemy.pursuit.known_position.y() > 2.f;
	if ( ! enemy.is_lookout() && is_searching && ! enemy.pursuit.is_roof_seen && is_on_roof && knows && pos.y() < 2.f && ! enemy.pursuit.is_reachable )
	{
		enemy.perception.last_seen_position = find_lookout( game, enemy.pursuit.known_position, pos );
	}

	// 探す : 最後に見聞きした所まで、時間をかけてでも必ず行く。着いたら、まわりと隠れ場所を見て回る。それでも見つからなければ、あきらめて元の巡回に戻る
	if ( enemy.alert.state == ai::AlertState::Searching && enemy.pursuit.since_detected > 0.f )
	{
		constexpr float give_up_time = 22.f, approach_limit = 40.f;
		if ( enemy.pursuit.since_detected <= dt * 1.5f ) { enemy.pursuit.has_arrived = false; enemy.pursuit.search_time = enemy.pursuit.approach_time = enemy.pursuit.stuck_time = 0.f; enemy.pursuit.searched.clear(); enemy.pursuit.peek = SIZE_MAX; }    // たったいま見失った

		const bool can_walk_there = enemy.pursuit.is_reachable && ( ! enemy.is_lookout() || is_on_roof || enemy.pursuit.was_chasing );    // 見張りが地面まで降りるのは、自分で見つけた相手を追うときだけ
		if ( ! enemy.pursuit.has_arrived )
		{
			if ( can_walk_there && knows ) { enemy.perception.last_seen_position = enemy.pursuit.climb_goal.value_or( enemy.pursuit.known_position ); }
			const Vector to_goal = enemy.perception.last_seen_position - pos;
			enemy.pursuit.approach_time += dt;
			enemy.pursuit.stuck_time = enemy.footing.walk_speed < 0.1f ? enemy.pursuit.stuck_time + dt : 0.f;    // 壁ぎわなど、そこまでは寄れない所
			enemy.pursuit.has_arrived = ( std::hypot( to_goal.x(), to_goal.z() ) < 1.f && std::abs( to_goal.y() ) < 1.f ) || enemy.pursuit.stuck_time > 1.5f || enemy.pursuit.approach_time > approach_limit;
			if ( enemy.pursuit.has_arrived && can_walk_there ) { enemy.perception.last_seen_position = pos; }
		}
		else { enemy.pursuit.search_time += dt; }

		if ( enemy.pursuit.search_time < give_up_time )
		{
			enemy.alert.awareness = ( std::max )( enemy.alert.awareness, 0.55f );
			enemy.alert.search_timer = enemy.alert.search_duration;
			if ( enemy.pursuit.has_arrived && ( can_walk_there || ( ! enemy.is_lookout() && ! is_on_roof ) ) ) { search_around( game, enemy ); }
		}
		else
		{
			enemy.alert.awareness = 0.f;
		}
	}
	else if ( enemy.alert.state != ai::AlertState::Searching )
	{
		enemy.pursuit.search_time = enemy.pursuit.approach_time = enemy.pursuit.stuck_time = 0.f;
		enemy.pursuit.has_arrived = false;
		enemy.pursuit.peek = SIZE_MAX;
		enemy.pursuit.look_timer = 0.f;
		enemy.pursuit.searched.clear();
	}
}

void EnemySearchSystem::watch_item( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& stage = game.stage;
	auto& run = game.run;

	const float dt = time_manager_->get_delta_time();
	const Vector pos = enemy.transform.transform.get_position();
	const Vector eye = pos + Vector( 0.f, enemy.perception.eye_height, 0.f );

	// target の手前まで、さえぎる物が無いか
	auto is_clear = [&] ( const Vector& target )
	{
		const Vector to = target - eye;
		return to.length() <= 0.6f || ! physics_manager_->ray_test( eye, target - to * ( 0.6f / to.length() ) );
	};

	// 入口の前から、台の方を向いて少し見ていると、品物が無いのに気づく（背を向けて通り過ぎるだけなら気づかない）
	if ( ! enemy.is_lookout() && run.has_item && ! run.is_alarm_raised && ( stage.item_position - pos ).length() < 5.2f
		&& ai::is_in_view_cone( eye, enemy.transform.transform.forward(), enemy.perception.cone, stage.item_position ) && is_clear( stage.item_position ) )
	{
		enemy.pursuit.empty_time += dt;
		if ( enemy.pursuit.empty_time > 1.f ) { chase::raise_alarm( game, "品物が無いのに気づかれた", stage.item_position ); }
	}
	else
	{
		enemy.pursuit.empty_time = ( std::max )( 0.f, enemy.pursuit.empty_time - dt );
	}
}

void EnemySearchSystem::search_around( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& stage = game.stage;
	auto& run = game.run;
	auto& player = game.player;

	const Vector pos = enemy.transform.transform.get_position();
	const float  dt  = time_manager_->get_delta_time();

	const Vector to_goal = enemy.perception.last_seen_position - pos;
	enemy.pursuit.stuck_time = enemy.footing.walk_speed < 0.1f ? enemy.pursuit.stuck_time + dt : 0.f;
	if ( ( std::hypot( to_goal.x(), to_goal.z() ) > 1.f || std::abs( to_goal.y() ) > 1.f ) && enemy.pursuit.stuck_time < 1.5f ) { return; }

	enemy.pursuit.look_timer += dt;
	if ( enemy.pursuit.peek < stage.hideouts.size() )
	{
		// 隠れ場所の前に立って、中をのぞく。のぞき終わるまでに出れば、見られはするが、捕まらずに逃げられる
		constexpr float peek_time = 2.6f;
		const auto& h = stage.hideouts[ enemy.pursuit.peek ];
		const float goal = std::atan2( ( h.rect.min_x + h.rect.max_x ) * 0.5f - pos.x(), ( h.rect.min_z + h.rect.max_z ) * 0.5f - pos.z() );
		const Vector forward = enemy.transform.transform.forward();
		const float yaw = std::atan2( forward.x(), forward.z() );
		core::math::Quaternion turn;
		turn.set_yaw_pitch_roll( yaw + std::clamp( std::remainder( goal - yaw, 6.2831853f ), -5.f * dt, 5.f * dt ), 0.f, 0.f );
		enemy.transform.transform.set_rotation( turn );
		if ( enemy.pursuit.look_timer <= dt * 1.5f ) { chase::say( game, enemy, "comeout" ); }
		if ( enemy.pursuit.look_timer < peek_time ) { return; }

		if ( player.hiding.phase == HidingComponent::Phase::Inside && player.hiding.hideout == enemy.pursuit.peek )
		{
			run.attacker = enemy.index;
			chase::record_notice( game, & enemy, "" );
			run.alarm_cause = "隠れ場所をのぞかれた（同じ所に長く隠れていた）";
			chase::fail_run( game );
			return;
		}
	}
	else
	{
		// 着いた所で、ぐるりと見回す
		constexpr float look_time = 1.4f;
		core::math::Quaternion turn;
		turn.set_yaw_pitch_roll( std::atan2( enemy.transform.transform.forward().x(), enemy.transform.transform.forward().z() ) + 4.f * dt, 0.f, 0.f );
		enemy.transform.transform.set_rotation( turn );
		if ( enemy.pursuit.look_timer < look_time ) { return; }
	}

	// 次は、最後に見た所の近くで、まだ見ていない所のうち、歩いて一番近い所。
	// 番号 : 地上の見る所 → 屋根の見る所 → 隠れ場所。追っていた相手を探すときだけ、隠れ場所の中も見る
	enemy.pursuit.look_timer = enemy.pursuit.stuck_time = 0.f;
	enemy.pursuit.peek = SIZE_MAX;
	constexpr float search_radius = 9.f;
	const std::size_t roofs = stage.lookouts.size(), hideouts = roofs + stage.roof_lookouts.size(), count = hideouts + ( enemy.pursuit.was_chasing ? stage.hideouts.size() : 0 );
	auto get_point = [&] ( std::size_t i )
	{
		if ( i < roofs )    { return stage.lookouts[ i ]; }
		if ( i < hideouts ) { return stage.roof_lookouts[ i - roofs ]; }
		const auto& e = stage.hideouts[ i - hideouts ].exit;
		return Vector( e.x, stage.hideouts[ i - hideouts ].floor, e.z );
	};

	std::size_t best = count;
	float best_length = 16.f;
	std::vector< Vector > path;
	for ( std::size_t i = 0; i < count; ++i )
	{
		const Vector point = get_point( i );
		if ( std::hypot( point.x() - enemy.pursuit.known_position.x(), point.z() - enemy.pursuit.known_position.z() ) > search_radius || std::abs( point.y() - enemy.pursuit.known_position.y() ) > 2.f ) { continue; }
		if ( std::find( enemy.pursuit.searched.begin(), enemy.pursuit.searched.end(), i ) != enemy.pursuit.searched.end() || ! stage.navmesh->find_path( pos, point, path ) || path.empty() || ( path.back() - point ).length() > 1.2f ) { continue; }

		float length = 0.f;
		Vector from = pos;
		for ( const auto& p : path ) { length += ( p - from ).length(); from = p; }

		if ( i < hideouts && length < 1.5f ) { enemy.pursuit.searched.push_back( i ); continue; }    // いま立っている所
		if ( i >= hideouts )
		{
			if ( std::hypot( point.x() - enemy.pursuit.known_position.x(), point.z() - enemy.pursuit.known_position.z() ) > PursuitComponent::peek_radius ) { continue; }    // 少し離れて隠れれば、見つからない
			if ( enemy.pursuit.search_time < 7.f ) { continue; }    // まず、まわりを見て回る。長く隠れているほど、中をのぞかれやすくなる
			length *= 0.5f;                             // その後は、隠れ場所を先に見る
		}
		if ( length < best_length ) { best = i; best_length = length; }
	}

	if ( best < count )
	{
		enemy.pursuit.searched.push_back( best );
		if ( best >= hideouts ) { enemy.pursuit.peek = best - hideouts; }
		enemy.perception.last_seen_position = get_point( best );
	}
}

core::math::Vector EnemySearchSystem::find_lookout( const chase::Game& game, const core::math::Vector& target, const core::math::Vector& from ) const
{
	auto& stage = game.stage;

	const Vector chest = target + Vector( 0.f, 1.f, 0.f );
	Vector best( target.x(), 0.f, target.z() );    // どこからも見えなければ真下へ
	float best_distance = 1000.f;

	for ( const auto& p : stage.lookouts )
	{
		const Vector eye = p + Vector( 0.f, 1.f, 0.f );
		const Vector to = chest - eye;
		const float distance = ( p - from ).length();

		if ( distance < best_distance && to.length() <= 18.f && ! physics_manager_->ray_test( eye, chest - to * ( 0.6f / to.length() ) ) )
		{
			best = p;
			best_distance = distance;
		}
	}

	return best;
}

std::optional< core::math::Vector > EnemySearchSystem::find_climb_goal( const chase::Game& game, const chase::Enemy& enemy, const core::math::Vector& target ) const
{
	auto& stage = game.stage;

	const Vector pos = enemy.transform.transform.get_position();

	// 階段と板は、歩ける面の外にある（端から端へ渡るだけ）。その途中にいる相手には、通り抜けて向こうの端まで行けば会える
	for ( const auto& crossing : stage.crossings )
	{
		if ( crossing.is_jump ) { continue; }
		const Vector middle = crossing.via.value_or( crossing.b );
		const float low = ( std::min )( crossing.a.y(), crossing.b.y() ), high = ( std::max )( crossing.a.y(), crossing.b.y() );
		if ( target.y() < low + 0.25f || target.y() > high - 0.25f ) { continue; }

		const Vector along( middle.x() - crossing.a.x(), 0.f, middle.z() - crossing.a.z() ), to( target.x() - crossing.a.x(), 0.f, target.z() - crossing.a.z() );
		const float t = std::clamp( ( to.x() * along.x() + to.z() * along.z() ) / ( along.x() * along.x() + along.z() * along.z() ), 0.f, 1.f );
		if ( ( to - along * t ).length() > 0.8f && ! crossing.via ) { continue; }
		const Vector last( crossing.b.x() - middle.x(), 0.f, crossing.b.z() - middle.z() );
		if ( ( to - along * t ).length() > 0.8f && crossing.via )
		{
			const Vector rest( target.x() - middle.x(), 0.f, target.z() - middle.z() );
			const float k = std::clamp( ( rest.x() * last.x() + rest.z() * last.z() ) / ( last.x() * last.x() + last.z() * last.z() ), 0.f, 1.f );
			if ( ( rest - last * k ).length() > 0.8f ) { continue; }
		}

		auto get_length = [&] ( const Vector& goal )
		{
			std::vector< Vector > path;
			if ( ! stage.navmesh->find_path( pos, goal, path ) ) { return 0.f; }
			float length = 0.f;
			Vector from = pos;
			for ( const auto& p : path ) { length += ( p - from ).length(); from = p; }
			return length;
		};
		return get_length( crossing.a ) > get_length( crossing.b ) ? crossing.a : crossing.b;    // 遠い方の端が、向こう側
	}
	return std::nullopt;
}

bool EnemySearchSystem::can_reach( const chase::Game& game, const chase::Enemy& enemy, const core::math::Vector& goal ) const
{
	auto& stage = game.stage;

	std::vector< Vector > path;
	if ( ! stage.navmesh->find_path( enemy.transform.transform.get_position(), goal, path ) || path.empty() ) { return false; }

	// つながっていない所へは、途中までの道が返る
	const Vector rest = goal - path.back();
	const float height = goal.y() < 2.f ? 1.9f : 0.8f;    // 木箱や車の上なら、すぐ下まで行けばよい（そこから撃つ）
	return std::hypot( rest.x(), rest.z() ) < 1.6f && std::abs( rest.y() ) < height;
}

} // namespace blue_sky::ecs
