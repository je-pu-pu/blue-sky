#pragma once

namespace core::ecs { class EntityManager; }

namespace blue_sky
{

class FrameStageTimer;

/**
 * 本編の System を、段階（ecs::system_phase）ごとに動かす
 *
 * どの System がどの順に動くかは、System を足すときの優先度（ObjectFactory::setup_systems・ecs::system_phase）で決まる。
 * ここは EntityManager::update( 最初, 最後 ) を段階の名前で呼ぶだけで、個々の System を知らない。
 * 分けて動かすのは、シーンが段階の間に System でない仕事（物理を進める・カメラ・ゴールの判定）を挟むため
 *
 * 物体を作る・名前で引く・やり直す・片付けるのは ObjectFactory
 */
class ObjectUpdater
{
private:
	core::ecs::EntityManager* entity_manager_;		///< 物体の Entity と System（GameMain が渡す）
	FrameStageTimer* stage_timer_ = nullptr;		///< 開発用 : System ごとの時間を測る先（nullptr なら測らない。BLUE_SKY_DEBUG_FRAME_STAGES）

public:
	explicit ObjectUpdater( core::ecs::EntityManager* entity_manager ) : entity_manager_( entity_manager ) { }

	/// 開発用 : update の System ごとの時間を測る先を渡す（nullptr で測らない。GamePlayScene が BLUE_SKY_DEBUG_FRAME_STAGES のときに渡す）
	void set_stage_timer( FrameStageTimer* timer ) { stage_timer_ = timer; }

	void update_input();			///< 入力の部品から、プレイヤーを操作する
	void update();					///< 物体を動かす（物理を進める前）
	void update_transforms();		///< 剛体の位置を、位置の正（TransformComponent）へ写す（物理を進めた後）
	void update_player_contact();	///< プレイヤーに接している物体との当たりを起こす
	void update_contact();			///< 物体どうしの当たりを全部起こし、頼まれたこと（スイッチ・音）を行う
	void update_held_balloon();		///< プレイヤーが持っている風船を手元に合わせ直す（プレイヤーの位置が決まった後）
};

} // namespace blue_sky
