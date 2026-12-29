#pragma once

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>
#include <blue_sky/ecs/component/BalloonHoldComponent.h>
#include <blue_sky/ecs/component/PlayerBehaviorComponent.h>

#include <vector>

namespace blue_sky { struct GameObjectContext; }

namespace blue_sky::ecs
{

/**
 * プレイヤーがつかまる風船（BalloonHoldComponent）を動かす（以前の Balloon::update）
 *
 * - つかまれていない : 始めの位置でふわふわと上下し、1 フレームに 1 度回る
 * - つかまれている（holder_id がある。当たりの決まりが書く）: つかんだ物体の手元に置き、向きを 0 にする。
 *   つかんだ物体が別の風船を持った・風船の動作が終わったら割れる（死ぬ）。動作が終わりかけの間は点滅する（描画の部品の is_hidden）
 *
 * 死んだ風船も以前と同じく動かし続ける（割れた風船は、つかまれていなければ始めの位置へ戻る。描かず、当たりも起こさない）
 */
class BalloonHoldSystem : public core::ecs::System< BalloonHoldComponent, core::ecs::TransformComponent >
{
private:
	const GameObjectContext*			context_;	///< 時間
	std::vector< core::ecs::EntityId >	id_list_;	///< 作った順に回すための作業用の一覧（中身は使い回す）

public:
	explicit BalloonHoldSystem( const GameObjectContext* context ) : context_( context ) { }

	/// 全部の風船を動かす（作った順 = Entity の番号の順）
	void update() override;
};

/**
 * プレイヤーが持っている風船を、手元に合わせ直す
 *
 * 物理を進めてプレイヤーの位置が決まった後（system_phase::HELD_BALLOON）に動く。これが無いと、手元が 1 フレーム遅れてぶれる
 */
class HeldBalloonSystem : public core::ecs::System< PlayerBehaviorComponent >
{
private:
	const GameObjectContext*	context_;

public:
	explicit HeldBalloonSystem( const GameObjectContext* context ) : context_( context ) { }

	void update() override;
};

} // namespace blue_sky::ecs
