#pragma once

#include <core/ecs/Component.h>
#include <core/ecs/type.h>
#include <core/math/Vector.h>

#include <vector>

namespace blue_sky::ecs
{

/// 体が通り抜けられる物の揺れ。押されて動き、離れると揺れながら戻る（SwaySystem）
struct SwayComponent : public core::ecs::Component
{
	enum class Kind
	{
		Hang,		///< 綱から垂れた布 : 上の端を軸に振れる。parts は上から順の切れ端
		Canopy,		///< 張った布の屋根 : 沈む
		Stack,		///< 積んだ段ボール : 押し分けられる
	};

	struct Part
	{
		core::ecs::EntityId entity_id = 0;
		core::math::Vector home;			///< 揺れていないときの位置（底の真ん中）
		core::math::Vector offset;			///< ずれ (m)。Hang は x に、振れた角度 (rad)
		core::math::Vector velocity;
	};

	Kind kind = Kind::Hang;
	core::math::Vector origin;				///< Hang : 上の端の真ん中　ほか : 底の真ん中
	core::math::Vector size;				///< 揺れていないときの大きさ（Hang は x が幅）
	float yaw = 0.f;						///< Hang の、面の向き
	float clock = 0.f;						///< 風の時計。始まりをずらして、そろって揺れないようにする
	float side = 1.f;						///< 押された向き
	bool  is_touched = false;
	std::vector< Part > parts;
};

} // namespace blue_sky::ecs
