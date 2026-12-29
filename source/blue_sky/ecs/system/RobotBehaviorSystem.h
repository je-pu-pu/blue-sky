#pragma once

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>
#include <blue_sky/ecs/component/RobotBehaviorComponent.h>
#include <blue_sky/ecs/EntityObject.h>

#include <optional>
#include <vector>

namespace blue_sky
{
	struct GameObjectContext;
	namespace graphics { class ResourceResolver; }
}

namespace blue_sky::ecs
{

/**
 * 敵（RobotBehaviorComponent）を動かす（以前の Robot::update・shutdown）
 *
 * 状態の移り変わりは RobotBehaviorComponent の説明のとおり。動かし方（速度・向き・アニメーション・音・テクスチャ）は以前の Robot と同じ値。
 *
 * 敵 AI のテストシーンの部品・System（PerceptionSystem・AlertSystem・PatrolSystem）は、巡回の地点を持つ PatrolComponent だけを使い、
 * 見え方・警戒・動かし方は使わない（ここにまとめて持つ）。理由 :
 * - 見え方 : 本編の敵は距離 3・10・20 m の 3 段で視野の広さが変わり（真後ろも見える近さがある）、目の高さは 1.5 m。
 *   PerceptionComponent の視界錐（距離 1 つ・水平の半画角・上の制限）では同じ判定にならない。遮るもののレイも本編の物理の世界
 *   （core::physics::PhysicsManager::ray_test_closest。相手と自分を通り抜ける・死んだ物と通り抜けられる物を通り抜ける）で飛ばす必要がある
 * - 警戒 : 本編は「見えたら 3 秒注目 → 追う → 10 秒で諦める」の時間で決まる状態で、AlertComponent の発見度（上がり下がりする値）とは振る舞いが違う
 * - 動かし方 : PatrolSystem は位置（Transform）を直接動かす。本編の敵は剛体の速度で動く（重力・壁に当たる）
 * 物理の世界は 1 つにした（決定 1。本編も PhysicsManager）が、見え方・警戒・動かし方の違いは残るので寄せていない。
 *
 * 使う側は部品に書いて頼む : 追う相手は target_id、状態（ステージ・スクリプトのアクション）は mode、当たって止まるのは is_shutdown_requested
 */
class RobotBehaviorSystem : public core::ecs::System< RobotBehaviorComponent, core::ecs::TransformComponent >
{
	/// 相手を目で見られるか（距離ごとの視野・遮るもの）
	bool is_target_visible( core::ecs::EntityId id ) const;

public:
	using Mode = RobotBehaviorComponent::Mode;
	using Look = RobotBehaviorComponent::Look;

private:
	const GameObjectContext*			context_;		///< 物理（見えるかのレイ。nullptr なら遮るものは無いとみなす）・音・時間
	const graphics::ResourceResolver*	resources_;		///< モデルとテクスチャを引く先（nullptr ならテクスチャを設定しない。テスト）
	std::vector< core::ecs::EntityId >	id_list_;		///< 作った順に回すための作業用の一覧（中身は使い回す）

	/// 追う相手（いない・消えた・位置を持たないなら無い）。位置・速度・前・剛体は相手の部品から読む
	std::optional< EntityObject > find_target( const RobotBehaviorComponent& robot ) const;

	void update_robot( core::ecs::Entity& entity, RobotBehaviorComponent& robot );
	void shutdown( EntityObject& object, RobotBehaviorComponent& robot );

	/// 今の見た目のテクスチャをモデルのシェーダーに設定する（モデルは敵どうしで共有しているので、最後に動かした敵の見た目になる。以前と同じ）
	void apply_look( core::ecs::Entity& entity, const RobotBehaviorComponent& robot ) const;

public:
	RobotBehaviorSystem( const GameObjectContext* context, const graphics::ResourceResolver* resources );

	/// 全部の敵を動かす（作った順 = Entity の番号の順）
	void update() override;
};

} // namespace blue_sky::ecs
