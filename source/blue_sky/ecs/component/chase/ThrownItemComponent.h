#pragma once

#include <blue_sky/ecs/component/chase/ChaseInputComponent.h>

#include <core/ecs/Component.h>
#include <core/ecs/type.h>
#include <core/math/Vector.h>

#include <optional>

namespace blue_sky::ecs
{

/// 投げた花火・煙玉・石。使っていないときは地下に置き、使い回す（空き缶は NoisePropComponent）
struct ThrownItemComponent : public core::ecs::Component
{
	enum class Phase
	{
		Rest,		///< 使っていない
		Flying,		///< 飛んでいる（石は、跳ねて転がる間も）
		Live,		///< 効いている（花火が走り回る・石が落ちている）
	};

	ChaseItem item = ChaseItem::None;
	Phase phase = Phase::Rest;
	core::math::Vector velocity;
	core::math::Vector last_position;	///< このフレームに動く前の位置（途中で触れた物を調べる）
	float gravity = 9.8f;
	core::math::Vector thrown_from;		///< 投げた人のいた所（外した石で、敵がそちらを向く）
	float timer = 0.f;					///< 今の段階の、残り時間 (s)
	float noise_timer = 0.f;			///< 敵に聞こえる残り時間 (s)
	float yaw = 0.f, spin = 0.f;		///< 向きと、回った角度
	int   bounces = 0;
	std::optional< core::ecs::EntityId > effect;	///< ついて回る火花
};

} // namespace blue_sky::ecs
