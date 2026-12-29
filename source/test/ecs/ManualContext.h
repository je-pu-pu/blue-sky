#pragma once

#include <GameObject/GameObjectContext.h>

#include <blue_sky/ecs/SystemPhase.h>

#include <core/ecs/EntityManager.h>

namespace phase = blue_sky::ecs::system_phase;

/// System に渡す物理・時間の偽物（時間はテストが決める。音は無し）
struct ManualContext : public blue_sky::GameObjectContext
{
	float_t now = 0.f;		///< シーンが始まってからの秒
	float_t dt = 0.f;		///< 前のフレームからの秒

	explicit ManualContext( const core::physics::PhysicsManager* p = nullptr )
	{
		physics = p;
		scene_elapsed_time = [ this ] { return now; };
		delta_time = [ this ] { return dt; };
	}

	ManualContext( const ManualContext& ) = delete;		// 関数が自分を指しているので写さない

	/// 1 つの段階（ecs::system_phase）の System を動かす
	void run( core::ecs::EntityManager& manager, int priority, float_t delta, float_t elapsed = 0.f )
	{
		dt = delta;
		now = elapsed;
		manager.update( priority, priority );
	}
};
