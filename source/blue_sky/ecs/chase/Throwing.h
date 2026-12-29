#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/chase/ThrownItemComponent.h>

#include <cstddef>
#include <optional>

/**
 * 投げる・飛ばす物に共通の決まり : 投げはじめの位置と速さ・飛ぶ道
 *
 * 投げる ThrowSystem と、落ちる所を光らせる ThrowAimSystem が、同じ計算を使う（光った所に落ちる）
 */
namespace blue_sky::ecs::throwing
{

struct Launch
{
	core::math::Vector from, velocity;
	float gravity = 9.8f;

	core::math::Vector at( float time ) const { return from + velocity * time - core::math::Vector( 0.f, 0.5f * gravity * time * time, 0.f ); }
};

/// 押す長さで強さが変わる道具か（花火・煙玉・空き缶・パチンコ）
bool is_throwable( ChaseItem item );

/// あと何回投げられるか（煙玉は数に限りが無い）
int get_count( const ToolComponent& tool, ChaseItem item );

/// 選んでいる物を、いま投げられるか
bool can_throw( const chase::Game& game );

/// たまり具合 (0..1) から、飛び出す速さ (m/s)
float get_speed( ChaseItem item, float charge );

/// 飛んでいる物が、鐘やロボットなど硬い物に当たって落ちる。まっすぐ飛んでいた石も、ここからは重さで落ち、投げた人の手元までは戻らない
void drop_after_hit( ThrownItemComponent& item );

Launch get_launch( const core::physics::PhysicsManager& physics, const chase::Player& player, ChaseItem item, float charge );

/// 石が a から b へ飛ぶ間に、背中のスイッチを押す敵（いなければ無し）
std::optional< std::size_t > find_switch( const chase::Game& game, const core::math::Vector& a, const core::math::Vector& b );

/// 線分 ab と点 p の距離
float get_distance( const core::math::Vector& a, const core::math::Vector& b, const core::math::Vector& p );

} // namespace blue_sky::ecs::throwing
