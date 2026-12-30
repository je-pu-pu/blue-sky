#pragma once

#include "NoisePropComponent.h"

/// 触れると音が鳴る物の大きさ (m)。見た目と当たりで同じ値を使う
namespace blue_sky::ecs::noise_prop
{

constexpr float can_radius = 0.048f, can_length = 0.16f;		///< 本物より少し大きい（遠くから見て避けられるように）
constexpr float pot_radius = 0.14f, pot_height = 0.25f;
constexpr float bottle_radius = 0.055f, bottle_height = 0.30f;
constexpr float bottle_hit_radius = 0.17f, pot_hit_radius = 0.20f;		///< 飛んできた物が当たったことにする、真ん中からの距離 (m)。狙って当てやすいよう、見た目より大きい

inline float get_height( NoisePropComponent::Kind kind )
{
	switch ( kind )
	{
	case NoisePropComponent::Kind::Pot:    return pot_height;
	case NoisePropComponent::Kind::Bottle: return bottle_height;
	default:                               return can_radius;
	}
}

/// 飛んできた物が当たったら、その場で割れるか
inline bool is_breakable( NoisePropComponent::Kind kind ) { return kind != NoisePropComponent::Kind::Can; }

inline float get_hit_radius( NoisePropComponent::Kind kind ) { return kind == NoisePropComponent::Kind::Pot ? pot_hit_radius : bottle_hit_radius; }

/// 1 辺 1 の模型を伸ばす倍率
inline core::math::Vector get_scale( NoisePropComponent::Kind kind )
{
	switch ( kind )
	{
	case NoisePropComponent::Kind::Pot:    return core::math::Vector( pot_radius * 2.f, pot_height, pot_radius * 2.f );
	case NoisePropComponent::Kind::Bottle: return core::math::Vector( bottle_radius * 2.f, bottle_height, bottle_radius * 2.f );
	default:                               return core::math::Vector( can_length, can_radius * 2.f, can_radius * 2.f );
	}
}

} // namespace blue_sky::ecs::noise_prop
