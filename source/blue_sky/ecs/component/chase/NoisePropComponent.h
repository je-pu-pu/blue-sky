#pragma once

#include <core/ecs/Component.h>
#include <core/ecs/type.h>
#include <core/math/Vector.h>

#include <vector>

namespace blue_sky::ecs
{

/**
 * 触れると音が鳴る物（空き缶・植木鉢・瓶）
 *
 * 位置は TransformComponent、敵に聞こえるかは同じ Entity の PerceivableComponent（鳴っている間だけ、聞こえる）
 */
struct NoisePropComponent : public core::ecs::Component
{
	enum class Kind
	{
		Can,	///< 空き缶 : 触れると転がる。拾って投げられる
		Pot,	///< 植木鉢 : 触れると落ちて割れる。飛んできた物が当たると、その場で割れる
		Bottle,	///< 瓶 : 割れ方は植木鉢と同じ。小さく、音が違う
	};

	Kind kind = Kind::Can;
	core::math::Vector home;				///< 最初に置いてある所
	float home_yaw = 0.f;
	core::math::Vector fall_direction;		///< 植木鉢・瓶が落ちていく向き

	core::math::Vector velocity;
	bool  is_moving = false;
	bool  is_broken = false;				///< 割れたか（植木鉢・瓶）
	bool  is_held = false;					///< 手に持っているか（空き缶）
	float yaw = 0.f, roll = 0.f;			///< 転がっている向きと、回った角度
	float touch_timer = 0.f;				///< もう一度触れるまでの残り時間 (s)
	float noise_timer = 0.f;				///< 敵に聞こえる残り時間 (s)

	core::ecs::EntityId plant_id = 0;				///< 植わっている草の見た目（植木鉢だけ）
	std::vector< core::ecs::EntityId > shards;		///< 割れたときに散るかけら（DebrisComponent を持つ）
};

} // namespace blue_sky::ecs
