#pragma once

#include "ChaseStageFile.h"

/**
 * 100m 四方の追いかけっこのステージ（enemy_ai_test_chase_large）の配置。26m のステージ（ChaseStageLayout.h）とは別の物
 *
 * 上から見た形（+z が北、+x が東）: 14m おきに 7 × 7 の区画。建物どうしの間は 2.5m の路地で、真ん中の 3 × 3 は広場
 *
 *   層 : 地面 → 2 階（3.2m）→ 3 階（6.4m）→ 屋上（9.6m）→ 高い塔（16m）
 *   1 階ぶん（3.2m）は、飛び降りても無傷。2 階ぶんはけがをする。塔の上から地面までは助からない
 *
 *   品物は、広場の真ん中の赤い塔の、9.6m の部屋にある。行き方は 3 つ
 *     - 広場から、塔の外階段（遠回りの要らない道。広場の巡回と、塔を回る敵に見られやすい）
 *     - 南の屋上から、鉄橋（見張りがいて、部屋の入口に光のセンサーがある）
 *     - 西・東・北の高い塔から、細い渡り道で塔のてっぺんへ下り、天窓から入る（仕掛けは無いが、風に押されて落ちると助からない）
 */
namespace blue_sky::chase_stage
{

namespace large
{

constexpr float storey   = storey_height;     ///< 1 階ぶんの高さ (m)
constexpr float pitch    = 14.f;     ///< 区画の間隔
constexpr float building = 5.75f;    ///< 建物の 1 辺の半分
constexpr float half     = 50.f;     ///< 外壁の内側の 1 辺の半分
constexpr float lower_strip = 5.4f;  ///< 段のある建物の、低い方の幅（階段が収まる）
constexpr float beam_width = 0.3f;   ///< 細い渡り道の幅。しゃがんで真ん中にいれば、風に吹かれても縁の手前で残る
constexpr float beam_level = 5.f;    ///< その高さ（階）
constexpr float item_level = 3.f;    ///< 品物の部屋の高さ（階）

} // namespace large

/// ファイルの中身から組み立てる。開始の塔・真ん中の赤い塔・細い渡り道・外壁の形は、ChaseStageLayoutLarge.cpp で決める
Layout make_large_layout( const StageFile& file );

} // namespace blue_sky::chase_stage
