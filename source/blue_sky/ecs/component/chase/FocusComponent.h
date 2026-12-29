#pragma once

#include <core/ecs/Component.h>
#include <core/ecs/type.h>

#include <cstddef>
#include <vector>

namespace blue_sky::ecs
{

/// いま働きかけられる物（見ていて、手が届く物）
struct FocusComponent : public core::ecs::Component
{
	enum class Kind { None, Item, Hideout, Leave, EnemyBack, DownedEnemy, Drop, Stash, Can, Pickup, Zipline };

	Kind kind = Kind::None;
	std::size_t hideout = 0;			///< Hideout・Stash のとき
	std::size_t can = 0;				///< Can のとき（ChaseStageComponent::cans の番号）
	std::size_t pickup = 0;			///< Pickup のとき（ChaseStageComponent::pickups の番号）
	std::size_t zipline = 0;			///< Zipline のとき（ChaseStageComponent::ziplines の番号）
	std::size_t enemy = 0;				///< EnemyBack・DownedEnemy のとき（ChaseStageComponent::enemies の番号）

	// 見ている物の光
	std::vector< float > glow;			///< 物ごとの光り具合 (0..1)。並びは GlowComponent::object
	float glow_clock = 0.f;
};

} // namespace blue_sky::ecs
