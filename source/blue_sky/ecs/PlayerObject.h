#pragma once

#include <blue_sky/ecs/EntityObject.h>
#include <blue_sky/ecs/component/PlayerBehaviorComponent.h>
#include <blue_sky/ecs/component/PlayerInventoryComponent.h>

namespace blue_sky::ecs
{

/**
 * プレイヤー 1 人の部品（PlayerBehaviorComponent・PlayerInventoryComponent・剛体など）を包む窓口。使う間だけ作り、持ち続けない
 *
 * 1 人への操作（歩く・跳ぶ・投げる・風船をつかむ など）を部品への読み書きとして書く。System を呼ばないので、
 * どの System（PlayerInputSystem・PlayerBehaviorSystem・当たりの System）からも、シーンからも同じように使える。
 * 毎フレームの更新（足場・ジャンプ・風船とロケットの動き・速さの上限）は PlayerBehaviorSystem
 */
struct PlayerObject
{
	using ActionMode = PlayerBehaviorComponent::ActionMode;
	using ItemType = PlayerBehaviorComponent::ItemType;

	core::ecs::Entity*			entity;
	PlayerBehaviorComponent*	behavior;		///< 無ければ nullptr（プレイヤーでない）
	PlayerInventoryComponent*	inventory;		///< 持ち物（無ければ nullptr）
	EntityObject				object;
	core::physics::RigidBody*	body;			///< 剛体（無ければ nullptr。ステージを読む前）

	explicit PlayerObject( core::ecs::Entity* entity );

	bool is_valid() const { return behavior && object.is_valid(); }

	const core::Vector& location() const { return object.get_location(); }
	core::Vector velocity() const { return object.get_velocity(); }
	core::Vector front() const { return object.get_front(); }
	core::Vector right() const { return object.get_right(); }

	/// 状態を始めに戻し、剛体を質量 50・回らない・摩擦 0 にする（EntityObject::restart が呼ぶ）
	void restart();

	// ---- 操作 ----

	void step( float_t s );				///< 前（s が負なら後ろ）へ歩く
	void side_step( float_t s );		///< 右（s が負なら左）へ歩く
	void ladder_step( float_t s );		///< 梯子を、向いている上下の向きへ進む
	void stop();
	void stop_ladder_step();
	void jump();
	void clamber();						///< よじ登る（できなければ、よじ登りをやめる）
	void stop_clamber();
	void add_direction_degree( float_t d );
	void set_direction_degree( float_t d, bool force = false );		///< ロケットで飛んでいる間は変わらない（force なら変える）
	void set_pitch( float_t pitch );
	void add_eye_depth( float_t d );	///< 身を乗り出す（引く）
	void rocket( const core::Vector& direction );
	void throw_stone( const core::Vector& direction );
	void switch_scope_mode();
	void start_flickering();			///< 今の位置で揺らぎ始める
	void kill();						///< 倒れて、描かれず、当たりも起こさなくなる

	// ---- 触れた ----

	bool on_touch_balloon( core::ecs::EntityId balloon );	///< @return つかんだか
	bool on_touch_robot( bool is_chasing );					///< @return 相手に反応したか
	bool on_touch_ladder();									///< @return 梯子につかまったか
	void on_touch_static_object();

	// ---- 問い合わせ ----

	bool is_falling() const;
	bool is_falling_to_die() const;
	bool is_dead() const;
	core::Vector get_balloon_hold_location() const;			///< 風船を持つ手元の位置

	// ---- PlayerBehaviorSystem も使う ----

	void play_sound( const char_t* name, bool loop = false, bool force = true ) const;
	void stop_sound( const char_t* name ) const;
	void play_balloon_sound() const;
	void set_action_mode( ActionMode );
	void finish_rocketing();

private:
	void fade_out_sound( const char_t* name ) const;
	void set_eye_depth( float_t );
	void update_step_speed();
	bool can_running() const;
};

} // namespace blue_sky::ecs
