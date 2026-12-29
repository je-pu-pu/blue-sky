#pragma once

#include <blue_sky/ecs/component/AlertComponent.h>
#include <blue_sky/ecs/component/FpsPlayerComponent.h>
#include <blue_sky/ecs/component/PatrolComponent.h>
#include <blue_sky/ecs/component/PerceivableComponent.h>
#include <blue_sky/ecs/component/PerceptionComponent.h>
#include <blue_sky/ecs/component/chase/ChaseInputComponent.h>
#include <blue_sky/ecs/component/chase/ChaseRunComponent.h>
#include <blue_sky/ecs/component/chase/ChaseStageComponent.h>
#include <blue_sky/ecs/component/chase/FocusComponent.h>
#include <blue_sky/ecs/component/chase/FootingComponent.h>
#include <blue_sky/ecs/component/chase/GunComponent.h>
#include <blue_sky/ecs/component/chase/HealthComponent.h>
#include <blue_sky/ecs/component/chase/HidingComponent.h>
#include <blue_sky/ecs/component/chase/PostureComponent.h>
#include <blue_sky/ecs/component/chase/PursuitComponent.h>
#include <blue_sky/ecs/component/chase/RobotBodyComponent.h>
#include <blue_sky/ecs/component/chase/SentryComponent.h>
#include <blue_sky/ecs/component/chase/ToolComponent.h>
#include <blue_sky/ecs/component/chase/ViewMoveComponent.h>
#include <blue_sky/ecs/component/chase/VoiceComponent.h>

#include <core/ecs/component/CameraComponent.h>
#include <core/ecs/component/RigidBodyComponent.h>
#include <core/ecs/component/TransformComponent.h>

#include <optional>
#include <vector>

namespace core::ecs { class Entity; class EntityManager; }
namespace core::physics { class PhysicsManager; }

/**
 * 追いかけっこの登場物のコンポーネントを、まとめて読み書きする窓口
 *
 * System が使う間だけ find_game() で作り、持ち続けない（中身はコンポーネントへの参照だけで、状態を持たない）。
 * 複数の System から使う操作（言葉を言う・警報を鳴らす・1 回を終える など）は、コンポーネントに書くだけの関数として置く。
 */
namespace blue_sky::ecs::chase
{

struct Player
{
	core::ecs::Entity*				entity;
	core::ecs::TransformComponent&	transform;
	core::ecs::CameraComponent&		camera;
	core::ecs::RigidBodyComponent&	body;
	FpsPlayerComponent&				fps;
	PerceivableComponent&			perceivable;
	HealthComponent&				health;
	PostureComponent&				posture;
	HidingComponent&				hiding;
	ToolComponent&					tool;
	FocusComponent&					focus;
	ViewMoveComponent&				view;
	ChaseInputComponent::Input&		input;

	const core::math::Vector& get_position() const { return transform.transform.get_position(); }
	core::math::Vector get_eye() const { return get_position() + camera.eye_offset; }
	core::math::Vector get_chest() const { return get_position() + core::math::Vector( 0.f, posture.get_chest_height(), 0.f ); }    ///< 敵が狙う所
};

struct Enemy
{
	std::size_t						index;		///< ChaseStageComponent::enemies の番号
	core::ecs::Entity*				entity;
	core::ecs::TransformComponent&	transform;
	PerceptionComponent&			perception;
	AlertComponent&					alert;
	PatrolComponent&				patrol;
	PursuitComponent&				pursuit;
	FootingComponent&				footing;
	GunComponent&					gun;
	VoiceComponent&					voice;
	RobotBodyComponent&				body;
	SentryComponent*				sentry;		///< 屋根の見張りでも門番でもなければ nullptr

	/// 屋根の見張りか
	bool is_lookout() const { return sentry && ! sentry->is_gatekeeper; }

	/// 何があっても持ち場を離れない門番か
	bool is_gatekeeper() const { return sentry && sentry->is_gatekeeper; }
};

struct Game
{
	core::ecs::EntityManager&	entity_manager;
	ChaseStageComponent&		stage;
	ChaseRunComponent&			run;
	Player						player;
	std::vector< Enemy >		enemies;

	/// 終わりの演出中でないか
	bool is_playing() const { return run.end == ChaseRunComponent::End::None; }
};

/// 追いかけっこのステージが無ければ（ほかのシーン）、無し
std::optional< Game > find_game( core::ecs::EntityManager& entity_manager );

/// 物の位置と大きさ（無ければ nullptr）
core::ecs::TransformComponent* find_transform( Game& game, core::ecs::EntityId id );

// ---- 調べる ----

/// from から point まで、プレイヤー自身のほかに、さえぎる物が無いか
bool is_open_to_player( const core::physics::PhysicsManager& physics, const Player& player, const core::math::Vector& from, const core::math::Vector& point );

/// from から下へ depth までの床の高さ
std::optional< float > find_floor( const core::physics::PhysicsManager& physics, const Player& player, const core::math::Vector& from, float depth );

// ---- 操作 ----

/// プレイヤーを、剛体ごと足元 feet へ動かす（速度は消す）
void teleport( Player& player, const core::math::Vector& feet );

/// しゃがむ・立つ（体の当たりの高さも変える）
void set_crouched( core::physics::PhysicsManager& physics, Player& player, bool is_crouched );

/// いまの視点から、次の視点まで time 秒かけて動かしはじめる
void begin_view_move( Player& player, float time );

/// 隠れ場所に、まだ入れるか（倒れた敵と自分を合わせて 2 まで）
bool has_room( const Game& game, std::size_t hideout );

/// 運んでいる敵を、隠れ場所に押し込む
void stash_carried( Game& game, std::size_t hideout );

/// 隠れ場所に入りはじめる
void begin_hiding( Game& game, std::size_t hideout );

/// 敵が言葉を言う（前の言葉は止める。tools/chase_assets/robot_voice.py の LINES）
void say( Game& game, Enemy& enemy, const char_t* line );

/// 背中のスイッチを切られて、動かなくなる（やり直すまで起きない）
void neutralize( Enemy& enemy );

/// position を調べに行かせる（プレイヤーを見つけたわけではないので、赤にはしない）。立ち番は、そちらを向くだけ
void investigate( Enemy& enemy, const core::math::Vector& position );

/// 警報 : 門を閉じ、敵を position へ向かわせる。1 回の中で鳴るのは 1 度だけ
void raise_alarm( Game& game, const string_t& cause, const core::math::Vector& position );

/// 気づかれた瞬間を、ロボットごとに覚える（捕まった後に見せ直す）。enemy : 気づいた敵（仕掛けに触れたなら nullptr）、sound : 聞かれた音・仕掛けの警報（見られたなら空）
void record_notice( Game& game, const Enemy* enemy, const string_t& sound );

/// 1 回を終える演出を始める（続きは ChaseRunSystem）
void begin_run_end( Game& game, ChaseRunComponent::End kind );

/// 捕まった・倒れた（どちらかは体力で決まる）
void fail_run( Game& game );

/// 全部を最初の状態へ戻す
void reset( core::physics::PhysicsManager& physics, Game& game );

} // namespace blue_sky::ecs::chase
