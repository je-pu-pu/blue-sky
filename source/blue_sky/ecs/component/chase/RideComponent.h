#pragma once

#include <core/ecs/Component.h>

#include <algorithm>
#include <cstddef>
#include <optional>

namespace blue_sky::ecs
{

/// 滑車（ジップライン）につかまっている様子
struct RideComponent : public core::ecs::Component
{
	static constexpr float hang = 2.05f;		///< 綱から足元までの長さ (m)
	static constexpr float reach = 1.3f;		///< 取っ手をつかめる、水平の距離 (m)
	static constexpr float noise_radius = 8.f;	///< 滑る音が敵に届く距離 (m)

	static constexpr float hop = 0.45f;			///< 上の端の綱は、これだけ高い。飛びついてつかむので、つま先が屋根の縁に当たらない

	/// 進んだ長さ along のとき、綱から足元まで (m)
	static float get_hang( float along ) { return hang + hop * std::clamp( 1.f - along / 0.6f, 0.f, 1.f ); }

	std::optional< std::size_t > line;			///< つかまっている綱（ChaseStageComponent::ziplines の番号）
	float along = 0.f;							///< 上の端から進んだ長さ (m)
	float speed = 0.f;							///< 滑る速さ (m/s)
};

} // namespace blue_sky::ecs
