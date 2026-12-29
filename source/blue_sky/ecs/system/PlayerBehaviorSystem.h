#pragma once

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>
#include <blue_sky/ecs/component/PlayerBehaviorComponent.h>

#include <vector>

namespace blue_sky
{
	struct GameObjectContext;
	namespace graphics { class ResourceResolver; }
}

namespace blue_sky::ecs
{

struct PlayerObject;

/**
 * プレイヤー（PlayerBehaviorComponent）の毎フレームの更新（以前の Player::update。値と順は以前と同じ）
 *
 * 足場・跳べるか・前の壁・よじ登れるか・のぞき込めるか・投げられるかを調べ、風船・ロケットの動作を進め、
 * 線の色・落ちる音・着地・死・速さの上限・重力を決める。
 * 1 人への操作（歩く・跳ぶ・つかむ など）は、部品を包む窓口 PlayerObject に置く（入力・当たりの System もそれを使い、この System を呼ばない）。
 *
 * 足場・壁を調べるレイと箱は物理の世界（GameObjectContext::physics。nullptr なら調べない = テスト）で飛ばす
 */
class PlayerBehaviorSystem : public core::ecs::System< PlayerBehaviorComponent, core::ecs::TransformComponent >
{
private:
	using ActionMode = PlayerBehaviorComponent::ActionMode;

	const GameObjectContext*			context_;		///< 物理・音・時間
	const graphics::ResourceResolver*	resources_;		///< 線の色を変えるモデルを引く先（nullptr なら変えない。テスト）
	std::vector< core::ecs::EntityId >	id_list_;		///< 作った順に回すための作業用の一覧（中身は使い回す）

	void update_player( PlayerObject );

	void update_on_footing( PlayerObject& );
	void update_jumpable( PlayerObject& );
	void update_jumping( PlayerObject& );
	void update_located_to_die( PlayerObject& );
	void update_facing_to_block( PlayerObject& );
	void update_can_clamber( PlayerObject& );
	void update_can_peer_down( PlayerObject& );
	void update_can_throw( PlayerObject& );
	void update_gravity( PlayerObject& );
	void limit_velocity( PlayerObject& );

	bool check_on_footing( const PlayerObject&, const core::Vector& from, float_t ray_length, bool include_soft_footing = false ) const;
	float_t get_footing_height( PlayerObject&, const core::Vector& from, bool include_soft_footing = false ) const;

	/// 箱が自分以外の壁・障害物に触れているか（offset は自分の位置・向きからの置き場所）
	bool is_box_touching_block( const PlayerObject&, const core::Vector& half, const core::Vector& offset ) const;

public:
	PlayerBehaviorSystem( const GameObjectContext* context, const graphics::ResourceResolver* resources );

	/// 全部のプレイヤーを動かす（作った順 = Entity の番号の順）
	void update() override;
};

} // namespace blue_sky::ecs
