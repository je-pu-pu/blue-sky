#pragma once

#include <blue_sky/ai/EnemyPerception.h>
#include <core/math/Vector.h>

/// 追いかけっこの敵の見た目の決まり（体を組み立てる・動かす・光を描く、で共通）
namespace blue_sky::ecs::robot
{

inline const core::math::Vector body_size( 0.62f, 1.30f, 0.40f );    ///< 胴の大きさ (m)
inline const core::math::Vector gatekeeper_size( 0.96f, 1.62f, 0.60f );    ///< 門番の胴。遠くからでも見分けられるよう、一回り大きい
constexpr float switch_radius = 0.30f;    ///< 背中のスイッチに石が当たったとみなす距離 (m)。見た目より少し甘くする

/// 背中のスイッチの真ん中。size : 立っているときの胴の大きさ
inline core::math::Vector get_switch_position( const core::math::Vector& feet, const core::math::Vector& forward, const core::math::Vector& size )
{
	return feet - forward * ( size.z() * 0.5f + 0.05f ) + core::math::Vector( 0.f, 0.92f * size.y() / body_size.y(), 0.f );
}

/// 灯の色。画面の印は出さず、敵自身の光と動きで状態を示す。is_wary : 倒れた仲間を見つけて、巡回に戻っても警戒しているか（黄色のまま）
inline core::math::Vector get_lamp_color( ai::AlertState state, bool is_wary )
{
	if ( is_wary && state == ai::AlertState::Unaware ) { state = ai::AlertState::Suspicious; }
	switch ( state )
	{
	case ai::AlertState::Suspicious: return core::math::Vector( 1.00f, 0.86f, 0.10f );
	case ai::AlertState::Searching:  return core::math::Vector( 1.00f, 0.45f, 0.05f );
	case ai::AlertState::Alarmed:    return core::math::Vector( 1.00f, 0.08f, 0.05f );
	default:                         return core::math::Vector( 0.45f, 0.80f, 0.95f );
	}
}

} // namespace blue_sky::ecs::robot
