#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

#include <vector>

namespace blue_sky::ecs
{

/// 飛んだ跡に残る、空気の筋（パチンコの石）。TrailSystem が跡を足して薄れさせ、TrailRenderSystem が描く
struct TrailComponent : public core::ecs::Component
{
	static constexpr float life = 1.1f;		///< 1 つの点が、消えるまでの時間 (s)

	struct Point
	{
		core::math::Vector position;
		float age = 0.f;
		bool  is_start = false;				///< 新しく飛びはじめた点（前の点とはつながない）
	};

	std::vector< Point > points;			///< 古い順
	bool is_flying = false;					///< 前のフレーム、飛んでいたか
};

} // namespace blue_sky::ecs
