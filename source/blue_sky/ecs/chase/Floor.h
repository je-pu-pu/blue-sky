#pragma once

#include <blue_sky/ecs/component/chase/ChaseStageComponent.h>

#include <algorithm>
#include <cmath>

/// 床の素材と、踏んだときの音の大きさ（自分とロボットの足音で共通）
namespace blue_sky::ecs::floor_kind
{

enum class Floor { Stone, Concrete, Wood, Iron, Tin };		///< 敷石（地面）・屋上・木の板・鉄の階段と橋・トタン
enum class Step { Sneak, Walk, Run };

inline constexpr Floor all[] = { Floor::Stone, Floor::Concrete, Floor::Wood, Floor::Iron, Floor::Tin };

/// 音の名前に使う（tools/chase_assets の FLOORS）
inline const char_t* get_name( Floor floor )
{
	constexpr const char_t* names[] = { "stone", "concrete", "wood", "iron", "tin" };
	return names[ static_cast< int >( floor ) ];
}

/// 足音が敵に届く距離 (m)。素材が響くほど、動きが激しいほど遠い。0 なら聞こえない
inline float get_noise_radius( Floor floor, Step step )
{
	constexpr float table[ 5 ][ 3 ] = {
		// しゃがむ・歩く・走る
		{ 0.f, 0.f,  10.f },    // 敷石
		{ 0.f, 0.f,  12.f },    // 屋上 : 下が空いていて、少し響く
		{ 2.f, 5.f,  12.f },    // 木の板 : きしむ
		{ 2.4f, 6.f, 14.f },    // 鉄の階段・橋 : 手すりまで震える
		{ 3.f, 7.5f, 16.f },    // トタン : 薄い板がたわんで鳴る
	};
	return table[ static_cast< int >( floor ) ][ static_cast< int >( step ) ];
}

/// 足元 p の床の素材
inline Floor get_floor( const ChaseStageComponent& stage, const core::math::Vector& p )
{
	auto is_on = [&] ( const std::vector< chase_stage::Beam >& floors ) { return std::any_of( floors.begin(), floors.end(), [&] ( const chase_stage::Beam& f ) { return f.rect.contains( p.x(), p.z(), 0.1f ) && std::abs( p.y() - f.top ) < 0.35f; } ); };
	auto is_in = [&] ( const std::vector< chase_stage::Rect >& rects, float margin ) { return std::any_of( rects.begin(), rects.end(), [&] ( const chase_stage::Rect& r ) { return r.contains( p.x(), p.z(), margin ); } ); };

	if ( is_on( stage.beams ) ) { return Floor::Wood; }
	if ( std::any_of( stage.planks.begin(), stage.planks.end(), [&] ( const chase_stage::Plank& b ) { return b.rect.contains( p.x(), p.z(), 0.1f ) && p.y() > b.low.y - 0.1f && p.y() < b.high.y + 0.3f; } ) ) { return Floor::Wood; }
	if ( is_on( stage.iron_floors ) ) { return Floor::Iron; }
	if ( p.y() < 0.3f && is_in( stage.noisy_floors, 0.f ) ) { return Floor::Tin; }
	if ( p.y() > 0.05f && is_in( stage.stairs, 0.1f ) ) { return Floor::Iron; }
	return p.y() > 2.f ? Floor::Concrete : Floor::Stone;
}

} // namespace blue_sky::ecs::floor_kind
