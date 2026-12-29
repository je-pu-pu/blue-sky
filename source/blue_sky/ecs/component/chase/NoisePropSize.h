#pragma once

#include "NoisePropComponent.h"

/// 触れると音が鳴る物の大きさ (m)。見た目と当たりで同じ値を使う
namespace blue_sky::ecs::noise_prop
{

constexpr float can_radius = 0.048f, can_length = 0.16f;		///< 本物より少し大きい（遠くから見て避けられるように）
constexpr float pot_radius = 0.14f, pot_height = 0.25f;

inline float get_height( NoisePropComponent::Kind kind ) { return kind == NoisePropComponent::Kind::Can ? can_radius : pot_height; }

} // namespace blue_sky::ecs::noise_prop
