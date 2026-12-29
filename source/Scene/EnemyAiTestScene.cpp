#include "EnemyAiTestScene.h"
#include "BinocularView.h"
#include "ChaseLean.h"
#include <blue_sky/DebugLog.h>
#include <blue_sky/Fader.h>
#include <core/graphics/DebugDraw.h>

#include <blue_sky/SceneManager.h>
#include <blue_sky/GameMain.h>
#include <blue_sky/graphics/GraphicsManager.h>
#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/Input.h>

#include <core/ecs/EntityManager.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/ecs/component/CameraComponent.h>
#include <core/ecs/component/ModelComponent.h>
#include <core/ecs/component/RenderComponent.h>
#include <core/ecs/component/RigidBodyComponent.h>

#include <blue_sky/ecs/component/FpsPlayerComponent.h>
#include <blue_sky/ecs/component/PerceivableComponent.h>
#include <blue_sky/ecs/component/PerceptionComponent.h>
#include <blue_sky/ecs/component/AlertComponent.h>
#include <blue_sky/ecs/component/PatrolComponent.h>
#include <blue_sky/ecs/component/SmokeComponent.h>

#include <core/ecs/system/RenderSystem.h>
#include <core/ecs/system/PhysicsSystem.h>
#include <blue_sky/ecs/system/FpsPlayerControlSystem.h>
#include <blue_sky/ecs/system/PerceptionSystem.h>
#include <blue_sky/ecs/system/AlertSystem.h>
#include <blue_sky/ecs/system/PatrolSystem.h>
#include <blue_sky/ecs/system/AlarmPropagationSystem.h>
#include <blue_sky/ecs/system/ParticleEffectSystem.h>
#include <blue_sky/ecs/system/ParticleEffectRenderSystem.h>
#include "ChaseSmoke.h"

#include <blue_sky/ai/EnemyPerception.h>

#include <core/TimeManager.h>
#include <core/input/InputManager.h>
#include <core/physics/PhysicsManager.h>
#include <core/math/Quaternion.h>
#include <core/sound/SoundManager.h>

#include <game/MainLoop.h>
#include <core/sound/Sound.h>

#include <imgui.h>

#include <sstream>
#include <cmath>

namespace blue_sky
{

using RigidBodyShapeType = core::physics::RigidBodyShapeType;
using core::ecs::TransformComponent;
using core::ecs::CameraComponent;
using core::ecs::ModelComponent;
using core::ecs::RenderComponent;
using core::ecs::RigidBodyComponent;

namespace
{

const Vector chase_body_size( 0.62f, 1.30f, 0.40f );    ///< 追いかけっこの敵の胴
constexpr float chase_arm_time = 1.3f;                  ///< 銃を持つ腕が、こちらを向ききるまでの時間 (s)
constexpr bool  chase_uses_jet = false;                 ///< 追いかけっこでジェットを使うか（最終的に入れるか未定なので、いったん切っている。true で戻る）
constexpr float chase_jump_impulse = 70.f * 3.43f;      ///< 追いかけっこの跳ぶ力 : 体重 70kg で 0.6m（chase_stage::jump_height）
constexpr std::size_t chase_enemy_count = 2;             ///< 路地を巡回する 1 体と、屋根の見張り 1 体

/// 警戒状態ごとの色（白/灰＝無警戒, 黄＝不審, 橙＝捜索, 赤＝警報）
core::Vector state_color( ai::AlertState s )
{
	switch ( s )
	{
	case ai::AlertState::Suspicious: return core::Vector( 1.f, 1.f, 0.f );
	case ai::AlertState::Searching:  return core::Vector( 1.f, 0.5f, 0.f );
	case ai::AlertState::Alarmed:    return core::Vector( 1.f, 0.f, 0.f );
	case ai::AlertState::Unaware:
	default:                         return core::Vector( 0.5f, 0.5f, 0.5f );
	}
}

/// 追いかけっこの敵の灯の色。画面の印は出さず、敵自身の光と動きで状態を示す
core::Vector lamp_color( ai::AlertState s )
{
	switch ( s )
	{
	case ai::AlertState::Suspicious: return core::Vector( 1.00f, 0.86f, 0.10f );
	case ai::AlertState::Searching:  return core::Vector( 1.00f, 0.45f, 0.05f );
	case ai::AlertState::Alarmed:    return core::Vector( 1.00f, 0.08f, 0.05f );
	default:                         return core::Vector( 0.45f, 0.80f, 0.95f );
	}
}

const char* state_name( ai::AlertState s )
{
	switch ( s )
	{
	case ai::AlertState::Suspicious: return "SUSPICIOUS";
	case ai::AlertState::Searching:  return "SEARCHING";
	case ai::AlertState::Alarmed:    return "ALARMED";
	case ai::AlertState::Unaware:
	default:                         return "UNAWARE";
	}
}

} // namespace

EnemyAiTestScene::EnemyAiTestScene( GameMain& game_main, StageKind kind )
	: Scene( game_main )
	, stage_kind_( kind )
{
	get_graphics_manager()->setup_default_shaders();
	get_graphics_manager()->load_paper_textures();

	// デバッグ表示の線（LOS レイの遮蔽やコーン可視化に使う）は get_debug_draw() に描く。物理のデバッグ表示は GameMain が物理の世界に渡してある

	// --- サウンド（仮）: 既存の media/sound, media/music から流用して割り当てる。
	// 現バックエンド(PortAudio)は 3D/ピッチ/パンが no-op なので、すべて位置なしで鳴らす。
	// load は事前ロード（play_sound は既ロード名を鳴らすだけ）。name!=file 形式で意味名に読み替える。
	{
		auto* sm = get_sound_manager();
		if ( kind == StageKind::Chase ) { load_chase_sounds(); }
		else
		{
		sm->load( "jump" );                       // ジャンプ
		sm->load( "land" );                       // 着地
		sm->load( "hit",        "damage-1" );     // 被弾・落下ダメージ
		sm->load( "down",       "dead" );         // やられ/捕捉
		sm->load_3d_sound( "detected", "robot-found" ); // 発見（見つけた敵の位置＝方向が分かる）
		sm->load( "umbrella",   "umbrella-get" ); // 傘を開く
		// 位置のある音は 3D（方向＋距離）でロード。リスナー＝プレイヤーの目。
		sm->load_3d_sound( "firework",   "rocket-burst" ); // 花火（陽動・投擲地点）
		sm->load_3d_sound( "smoke",      "balloon-burst" );// 煙玉（投擲地点）
		sm->load_3d_sound( "neutralize", "switch-off" );   // 無力化（対象の敵の位置）
		sm->load( "pickup",     "medal-get" );    // 目標収集
		sm->load( "clear",      "fin" );          // クリア
		sm->load_3d_sound( "beacon", "balloon" ); // 3D 確認用ビーコン（ループ）
		}
		// 背景の音（雨。追いかけっこは、青空の下の風）をループ再生
		if ( auto* bgm = sm->load_music( "bgm", kind == StageKind::Chase ? "chase-wind" : "rain" ) )
		{
			bgm->play( true );
		}
	}

	// System を追加（実行順が重要: 知覚 → 警戒 → 移動 → 物理 → 描画）
	get_entity_manager()->add_system< core::ecs::PhysicsSystem >( 5, get_physics_manager() );
	get_entity_manager()->add_system< blue_sky::ecs::FpsPlayerControlSystem >( 10, get_input(), get_physics_manager(), get_time_manager() );
	get_entity_manager()->add_system< blue_sky::ecs::PerceptionSystem >( 30, get_physics_manager() );
	get_entity_manager()->add_system< blue_sky::ecs::AlertSystem >( 40, get_time_manager() );
	get_entity_manager()->add_system< blue_sky::ecs::AlarmPropagationSystem >( 45 );
	get_entity_manager()->add_system< blue_sky::ecs::PatrolSystem >( 50, get_time_manager() );
	get_entity_manager()->add_system< blue_sky::ecs::ParticleEffectSystem >( 60, get_time_manager(), get_physics_manager(), get_graphics_manager() );
	get_entity_manager()->add_system< core::ecs::RenderSystem >( 1000, get_graphics_manager(), get_time_manager() );
	get_entity_manager()->add_system< blue_sky::ecs::ParticleEffectRenderSystem >( 1100, get_graphics_manager() );    // 画面の深度を読むので、ほかの物をすべて描いた後

	// --- プレイヤー（侵入者） ---
	player_ = get_entity_manager()->create_entity();
	player_transform_ = player_->add_component< TransformComponent >();
	player_transform_->transform.set_identity();
	player_transform_->transform.set_position( Vector( 0.f, 2.f, -10.f ) );
	player_spawn_ = Vector( 0.f, 2.f, -10.f );

	fps_player_ = player_->add_component< blue_sky::ecs::FpsPlayerComponent >();
	fps_player_->move_speed = 5.f;
	fps_player_->fly_enabled = true;  // ジェット（滞空）を有効化。空中で Space 長押しで上昇/滞空

	auto* player_rb = player_->add_component< RigidBodyComponent >();
	player_rb->shape_type = RigidBodyShapeType::Capsule;
	player_rb->shape_size = Vector( 0.3f, 1.0f, 0.f );
	player_rb->offset = Vector( 0.f, 0.8f, 0.f );
	player_rb->mass = 70.f;
	player_rb->angular_factor = Vector( 0.f, 0.f, 0.f );
	player_rb->friction = 0.1f;
	player_rb->collision_group = core::physics::CollisionGroup::Player;
	player_rb->collision_mask = core::physics::CollisionGroup::All;

	player_camera_ = player_->add_component< CameraComponent >();
	player_camera_->eye_offset = Vector( 0.f, 1.5f, 0.f );

	// プレイヤーを「知覚され得る対象」にする（敵はプレイヤー型を知らず、このタグで見る）
	player_->add_component< blue_sky::ecs::PerceivableComponent >();

	default_fov_ = player_camera_->fov;
	get_graphics_manager()->set_main_camera_info( player_transform_, player_camera_ );

	// --- 地面 ---
	{
		auto* e = get_entity_manager()->create_entity();
		auto* t = e->add_component< TransformComponent >();
		t->transform.set_identity();
		if ( kind != StageKind::Chase )    // 追いかけっこは、敷石を貼った床を自分で作る
		{
			e->add_component< RenderComponent >();
			auto* m = e->add_component< ModelComponent >();
			m->model = get_graphics_manager()->get_model_handle( get_graphics_manager()->load_model( "ground" ) );
		}

		auto* rb = e->add_component< RigidBodyComponent >();
		rb->shape_type = RigidBodyShapeType::Box;
		// 追いかけっこは、跳ぶのに接地の判定を使う。500m の箱だと、足元の短い線の判定が誤差で外れるので、小さくする
		const float ground_half = kind == StageKind::Chase ? 40.f : 500.f;
		rb->shape_size = Vector( ground_half, 1.f, ground_half );
		rb->offset = Vector( 0.f, -1.f, 0.f );
		rb->mass = 0.f;
	}

	// 花火（陽動の音源）。生成/破棄はせず使い回す。普段は地下へ退避し無音。
	firework_ = get_entity_manager()->create_entity();
	{
		auto* t = firework_->add_component< TransformComponent >();
		t->transform.set_identity();
		t->transform.set_position( Vector( 0.f, -1000.f, 0.f ) );

		auto* pv = firework_->add_component< blue_sky::ecs::PerceivableComponent >();
		pv->emitting_noise = false;
		pv->noise_loudness = 2.5f; // 花火は大音量（広く引きつける）
	}

	// 煙玉（視線を遮る球）。使い回す。普段は地下へ退避。
	smoke_ = get_entity_manager()->create_entity();
	{
		auto* t = smoke_->add_component< TransformComponent >();
		t->transform.set_identity();
		t->transform.set_position( Vector( 0.f, -1000.f, 0.f ) );

		auto* sm = smoke_->add_component< blue_sky::ecs::SmokeComponent >();
		sm->radius = 3.5f;
	}

	// 目標エンティティ（収集する黄色い小立方体）。出現候補 target_points_ はステージ側で決める。
	target_ = get_entity_manager()->create_entity();
	{
		auto* t = target_->add_component< TransformComponent >();
		t->transform.set_identity();
		t->scale = Vector( 0.5f, 0.5f, 0.5f );   // 0.5m の小立方体

		target_->add_component< RenderComponent >();
		auto* m = target_->add_component< ModelComponent >();
		auto* model  = get_graphics_manager()->clone_model( get_graphics_manager()->load_model( "box-1x1x1" ) );
		auto* shader = get_graphics_manager()->clone_shader( get_graphics_manager()->get_shader( "lit_unicolor" ) ); // 単色＋面陰影（ビルと同じ）
		shader->set_color( "color", Color( 1.f, 0.85f, 0.1f, 1.f ) ); // 黄色
		model->set_shader_at( 0, shader );
		remember_clone( model, shader );
		item_shader_ = cloned_shaders_.back();
		m->model = get_graphics_manager()->get_model_handle( model );
	}

	// --- ステージ形状（機構は共通・地形/敵/目標の配置だけ切り替える） ---
	if ( kind == StageKind::Large ) { build_stage_large(); }
	else if ( kind == StageKind::Chase ) { build_stage_chase(); }
	else                            { build_stage_compact(); }

	place_target();
	build_navmesh();

	if ( kind == StageKind::Chase ) { reset_chase(); }
}

void EnemyAiTestScene::build_stage_compact()
{
	nav_ground_half_ = 25.f;
	player_transform_->transform.set_position( Vector( 0.f, 2.f, -10.f ) );
	player_spawn_ = Vector( 0.f, 2.f, -10.f );

	// --- ステージ: 合成ビル（複数箱の組み合わせ）＋コネクタ（階段/橋） ---
	// center.y = half.y で底面を地面(y=0)に接地。描画・当たり・navmesh の穴が一致する。
	const Color wall_color( 0.62f, 0.62f, 0.66f, 1.f );  // ビル本体（冷たいグレー）
	const Color walk_color( 0.72f, 0.68f, 0.56f, 1.f );  // 通路（階段/橋・温かいグレー）

	// 合成ビルは階層の箱の「間に隙間」を空けて置く → コネクタ（階段/橋）は隙間だけを跨ぎ、
	// 屋上には乗り上げない。屋上は各箱の上面（別々の島）で、通行はオフメッシュ接続が担う。
	obstacles_ = {
		// 合成ビルA（西）: 2F 屋上 y3 x[-13,-9] ／ 隙間 x[-9,-7] ／ 3F 屋上 y5 x[-7,-3]
		{ Vector( -11.f, 1.5f, 12.f ), Vector( 2.0f, 1.5f, 2.0f ) },  // A-2F
		{ Vector(  -5.f, 2.5f, 12.f ), Vector( 2.0f, 2.5f, 2.0f ) },  // A-3F
		// 合成ビルB（東）: 3F 屋上 y5 x[3,7] ／ 隙間 x[7,9] ／ 2F 屋上 y3 x[9,13]
		{ Vector(   5.f, 2.5f, 12.f ), Vector( 2.0f, 2.5f, 2.0f ) },  // B-3F（西・橋側）
		{ Vector(  11.f, 1.5f, 12.f ), Vector( 2.0f, 1.5f, 2.0f ) },  // B-2F（東）
		// 遮蔽ビル（単箱・複数の高さ）
		{ Vector(  -8.f, 3.0f,  4.f ), Vector( 2.0f, 3.0f, 2.0f ) },  // h6
		{ Vector(   8.f, 2.5f,  4.f ), Vector( 2.0f, 2.5f, 2.0f ) },  // h5
		{ Vector(   0.f, 1.5f, 17.f ), Vector( 3.0f, 1.5f, 2.0f ) },  // h3（低い横長）
		{ Vector(   4.f, 1.0f, -2.f ), Vector( 1.5f, 1.0f, 1.5f ) },  // h2（低い遮蔽）
	};
	// ビルは外壁テクスチャ（facade）を貼る。数種を巡回して街の変化を出す。
	static const char_t* facades[] = {
		"media/model/building-wall-1.png",
		"media/model/building-wall-2.png",
		"media/model/building-wall-3.png",
		"media/model/building-side-dark.png",
		"media/model/building-white-side.png",
	};
	for ( std::size_t i = 0; i < obstacles_.size(); ++i )
	{
		spawn_solid_box( obstacles_[ i ].center, obstacles_[ i ].half, wall_color,
			facades[ i % ( sizeof( facades ) / sizeof( facades[ 0 ] ) ) ] );
	}

	// コネクタ（見た目の階段/橋 ＝ 縁と縁の隙間だけ）＋ オフメッシュ接続（端点は屋上の内側へ inset）。
	// 複数ルート: 屋上ネットワークへは 西(A-2F) と 東(B-2F) の2入口＝ループ。h6 遮蔽は見張り台。
	add_stairs( Vector( -11.f, 0.f, 18.f ), Vector( -11.f, 3.f, 14.f ), 2.5f, walk_color ); // 地上→A-2F（北）
	add_stairs( Vector(  -9.f, 3.f, 12.f ), Vector(  -7.f, 5.f, 12.f ), 2.0f, walk_color ); // A-2F→A-3F（隙間）
	add_bridge( Vector(  -3.f, 5.f, 12.f ), Vector(   3.f, 5.f, 12.f ), 2.0f, walk_color ); // A-3F→B-3F（橋）
	add_stairs( Vector(   7.f, 5.f, 12.f ), Vector(   9.f, 3.f, 12.f ), 2.0f, walk_color ); // B-3F→B-2F（隙間）
	add_stairs( Vector(  11.f, 0.f, 18.f ), Vector(  11.f, 3.f, 14.f ), 2.5f, walk_color ); // 地上→B-2F（北・2つ目の入口＝ループ）
	add_stairs( Vector(  -8.f, 0.f, -4.f ), Vector(  -8.f, 6.f,  2.f ), 2.5f, walk_color ); // 地上→h6 遮蔽の屋上（見張り台）

	// 屋上の遮蔽物（腰高の壁/箱＝敵の視線を遮るカバー。当たり＋LOS 遮蔽。navmesh には焼かない）。
	// リンク端点（z12）を避けて縁寄りに置く。敵はキネマティックなので素通りするが、プレイヤーの
	// 遮蔽・隠れ場所になり、屋上での見つかりにくさを作る。
	const Color cover_color( 0.48f, 0.50f, 0.52f, 1.f );
	auto cover = [&]( float cx, float roof, float cz, float hx, float hz, float h )
	{
		spawn_solid_box( Vector( cx, roof + h * 0.5f, cz ), Vector( hx, h * 0.5f, hz ), cover_color );
	};
	cover(  -5.f, 5.f, 13.4f, 1.6f, 0.2f, 1.0f ); // A-3F 北縁の壁
	cover( -6.2f, 5.f, 10.6f, 0.5f, 0.5f, 1.2f ); // A-3F 南西の箱
	cover(   5.f, 5.f, 10.6f, 1.6f, 0.2f, 1.0f ); // B-3F 南縁の壁
	cover(  6.2f, 5.f, 13.4f, 0.5f, 0.5f, 1.2f ); // B-3F 北東の箱
	cover( -11.f, 3.f, 11.0f, 1.6f, 0.2f, 1.0f ); // A-2F の壁
	cover(  11.f, 3.f, 13.0f, 1.6f, 0.2f, 1.0f ); // B-2F の壁
	cover(  -9.f, 6.f,  5.0f, 0.5f, 0.5f, 1.0f ); // h6 見張り台の箱

	// --- 敵（ウェイポイント巡回） ---
	spawn_enemy(
		Vector( 0.f, 0.f, 8.f ),
		{ Vector( -1.f, 0.f, 8.f ), Vector( 1.f, 0.f, 8.f ) } );

	spawn_enemy(
		Vector( 0.f, 0.f, 0.f ),
		{ Vector( 0.f, 0.f, 0.f ), Vector( 0.f, 0.f, 8.f ), Vector( 1.f, 0.f, 8.f ), Vector( 1.f, 0.f, 0.f ) } );

	// 地上→A-2F→A-3F を階段で上って屋上へ向かう敵（階層間コネクタの実証）
	spawn_enemy(
		Vector( -11.f, 0.f, 20.f ),
		{ Vector( -11.f, 0.f, 20.f ), Vector( -5.f, 5.f, 12.f ) } );

	// A-3F ↔ B-3F を橋で往復する敵（ビル間コネクタの実証）
	spawn_enemy(
		Vector( -5.f, 5.f, 12.f ),
		{ Vector( -5.f, 5.f, 12.f ), Vector( 5.f, 5.f, 12.f ) } );

	// --- 対空（地上に居たまま上を見る）。空が「基本は自由、でも油断できない」になるように置く ---
	// 橋（y5, x[-3,3], z12）の真下。屋上ネットワークへ飛んで上がる経路の上空を見張る。
	// 橋そのものが LOS を遮るので、橋の上を歩くぶんには見えず、脇の空へ出ると見つかる。
	spawn_enemy(
		Vector( 0.f, 0.f, 12.f ),
		{ Vector( -2.f, 0.f, 12.f ), Vector( 2.f, 0.f, 12.f ) },
		EnemyKind::AntiAir );

	// 南の接近路。スポーン（z-10）から街へ飛んで入ってくる空を見張る。
	// 既存の歩行ロボの巡回レーン（x0..1, z0..8）とは重ならない位置に置く。
	spawn_enemy(
		Vector( -3.f, 0.f, 2.f ),
		{ Vector( -4.f, 0.f, 2.f ), Vector( -2.f, 0.f, 2.f ) },
		EnemyKind::AntiAir );

	// --- 目標収集ゲーム: 要所（地上/各屋上/橋）に黄色い小立方体。取ると +1 で次へ。連続30でクリア ---
	// 位置は「拾う立方体の中心」。屋上/橋は面より少し上、地上は浮かせて視認しやすくする。
	target_points_ = {
		Vector( -14.f, 0.6f,  0.f ),   // 地上（南西）
		Vector(  -5.f, 5.6f, 12.f ),   // A-3F 屋上
		Vector(  14.f, 0.6f, 20.f ),   // 地上（北東）
		Vector(   0.f, 5.6f, 12.f ),   // 橋の上
		Vector(   5.f, 5.6f, 12.f ),   // B-3F 屋上
		Vector( -11.f, 3.6f, 12.f ),   // A-2F 屋上
		Vector(   0.f, 0.6f, -4.f ),   // 地上（南）
		Vector(  11.f, 3.6f, 12.f ),   // B-2F 屋上
		Vector(  -8.f, 6.6f,  4.f ),   // 遮蔽 h6 屋上
		Vector(   0.f, 3.6f, 17.f ),   // 遮蔽 h3 屋上
		Vector( -14.f, 0.6f, 20.f ),   // 地上（北西）
		Vector(   8.f, 5.6f,  4.f ),   // 遮蔽 h5 屋上
	};
}

void EnemyAiTestScene::build_stage_large()
{
	// 縦の動詞（飛ぶ/降りる/落下）をテストするための、広くて高低差の大きい街。
	// - 中央に高さ 15m の塔（屋上に marquee 目標）。ジェットは満タンでも一度に ~8m しか
	//   上がれないので、塔の側面のせり出し（ledge, y5/y10）に着地して燃料を回復しながら登る。
	// - 15m 落下は満タンでも致死（fall_lethal 17m/s ≒ 15m）なので、塔からの降下は傘が要る。
	// - 上空・広場を対空が見張り、「上＝基本自由でも油断できない」を広い空間で試す。
	nav_ground_half_ = 45.f;   // navmesh 地面を広く（物理地面は 500m で不変）
	player_transform_->transform.set_position( Vector( 0.f, 2.f, -26.f ) );
	player_spawn_ = Vector( 0.f, 2.f, -26.f );

	const Color wall_color ( 0.62f, 0.62f, 0.66f, 1.f );  // ビル本体（テクスチャ時は無視）
	const Color walk_color ( 0.72f, 0.68f, 0.56f, 1.f );  // 通路（階段/橋・単色で導線を目立たせる）
	const Color cover_color( 0.48f, 0.50f, 0.52f, 1.f );  // 屋上カバー

	// center.y == half.y で接地。top = 2*half.y。
	obstacles_ = {
		// 中央の塔（top 15）。屋上が一番高い目標。
		{ Vector(   0.f, 7.5f,   4.f ), Vector( 2.5f, 7.5f, 2.5f ) },  // T (top15)

		// 北の屋上チェーン（階段/橋で連結＝敵も巡回できる）
		{ Vector( -12.f, 3.0f,  16.f ), Vector( 3.0f, 3.0f, 3.0f ) },  // A (top6)
		{ Vector(  -4.f, 4.0f,  16.f ), Vector( 3.0f, 4.0f, 3.0f ) },  // B (top8)
		{ Vector(   4.f, 4.0f,  16.f ), Vector( 3.0f, 4.0f, 3.0f ) },  // C (top8)
		{ Vector(  12.f, 3.0f,  16.f ), Vector( 3.0f, 3.0f, 3.0f ) },  // D (top6)

		// 中層リング（飛ばないと屋上へ行けない＝縦のテスト）
		{ Vector( -18.f, 2.5f,   2.f ), Vector( 3.0f, 2.5f, 3.0f ) },  // E (top5・西)
		{ Vector(  18.f, 2.5f,   2.f ), Vector( 3.0f, 2.5f, 3.0f ) },  // F (top5・東)
		{ Vector( -13.f, 3.0f, -12.f ), Vector( 3.0f, 3.0f, 3.0f ) },  // G (top6・南西)
		{ Vector(  13.f, 3.0f, -12.f ), Vector( 3.0f, 3.0f, 3.0f ) },  // H (top6・南東)
		{ Vector(   0.f, 4.5f, -16.f ), Vector( 3.5f, 4.5f, 3.0f ) },  // I (top9・南の中層)

		// 低い遮蔽（地上の見通しを切る・カバー）
		{ Vector(  -7.f, 1.5f,  -4.f ), Vector( 2.0f, 1.5f, 2.0f ) },  // J (top3)
		{ Vector(   7.f, 1.5f,  -4.f ), Vector( 2.0f, 1.5f, 2.0f ) },  // K (top3)
		{ Vector( -22.f, 2.0f,  18.f ), Vector( 2.0f, 2.0f, 2.0f ) },  // L (top4・北西隅)
		{ Vector(  22.f, 2.0f,  18.f ), Vector( 2.0f, 2.0f, 2.0f ) },  // M (top4・北東隅)
	};
	// ビルは外壁テクスチャ（facade）を貼る。塔だけ縦長の外壁、他は数種を巡回して街の変化を出す。
	static const char_t* facades[] = {
		"media/model/building-wall-1.png",
		"media/model/building-wall-2.png",
		"media/model/building-wall-3.png",
		"media/model/building-side-dark.png",
		"media/model/building-white-side.png",
	};
	for ( std::size_t i = 0; i < obstacles_.size(); ++i )
	{
		const char_t* tex = ( i == 0 )
			? "media/model/building-200.png"                                   // 塔（高い）＝縦長 facade
			: facades[ i % ( sizeof( facades ) / sizeof( facades[ 0 ] ) ) ];
		spawn_solid_box( obstacles_[ i ].center, obstacles_[ i ].half, wall_color, tex );
	}

	// 塔のせり出し（ledge）: ジェットで一段ずつ登って燃料回復するための足場。navmesh には焼かない。
	// 満タンで地上→y5(北面)へ、y5→y10(南面)へ、y10→屋上へ。降りは傘（無いと致死）。
	spawn_solid_box( Vector( 0.f, 4.85f,  7.2f ), Vector( 2.0f, 0.15f, 1.2f ), walk_color ); // 北面 y5
	spawn_solid_box( Vector( 0.f, 9.85f,  0.8f ), Vector( 2.0f, 0.15f, 1.2f ), walk_color ); // 南面 y10

	// 北チェーンのコネクタ（階段/橋）。地上から2入口＝ループ。敵が屋上を巡回できる。
	add_stairs( Vector( -12.f, 0.f, 22.f ), Vector( -12.f, 6.f, 19.f ), 2.5f, walk_color ); // 地上→A
	add_stairs( Vector(  -9.f, 6.f, 16.f ), Vector(  -7.f, 8.f, 16.f ), 2.0f, walk_color ); // A→B
	add_bridge( Vector(  -1.f, 8.f, 16.f ), Vector(   1.f, 8.f, 16.f ), 2.0f, walk_color ); // B↔C（橋）
	add_stairs( Vector(   7.f, 8.f, 16.f ), Vector(   9.f, 6.f, 16.f ), 2.0f, walk_color ); // C→D
	add_stairs( Vector(  12.f, 0.f, 22.f ), Vector(  12.f, 6.f, 19.f ), 2.5f, walk_color ); // 地上→D（2つ目の入口）

	// 南の中層 I へ上る長い階段（top9）。地上パトロールが高所へ出る導線。
	add_stairs( Vector( 0.f, 0.f, -22.f ), Vector( 0.f, 9.f, -19.f ), 2.5f, walk_color ); // 地上→I

	// 屋上カバー（腰高の壁）。屋上での隠れ場所＆LOS 遮蔽。
	auto cover = [&]( float cx, float roof, float cz, float hx, float hz, float h )
	{
		spawn_solid_box( Vector( cx, roof + h * 0.5f, cz ), Vector( hx, h * 0.5f, hz ), cover_color );
	};
	cover(  -4.f, 8.f, 18.4f, 2.0f, 0.2f, 1.0f ); // B 北縁
	cover(   4.f, 8.f, 13.6f, 2.0f, 0.2f, 1.0f ); // C 南縁
	cover( -12.f, 6.f, 13.4f, 2.0f, 0.2f, 1.0f ); // A 南縁
	cover(  12.f, 6.f, 18.6f, 2.0f, 0.2f, 1.0f ); // D 北縁
	cover(   0.f, 9.f, -13.6f, 2.4f, 0.2f, 1.0f ); // I 南縁

	// --- 敵 ---
	// 地上パトロール（街路）。広いので数を増やす。
	spawn_enemy( Vector( -6.f, 0.f, 4.f ),
		{ Vector( -6.f, 0.f, 4.f ), Vector( 6.f, 0.f, 4.f ), Vector( 6.f, 0.f, -6.f ), Vector( -6.f, 0.f, -6.f ) } ); // 塔まわりを周回
	spawn_enemy( Vector( -12.f, 0.f, 8.f ),
		{ Vector( -12.f, 0.f, 8.f ), Vector( 12.f, 0.f, 8.f ) } ); // 北の大通り
	spawn_enemy( Vector( -18.f, 0.f, -8.f ),
		{ Vector( -18.f, 0.f, -8.f ), Vector( -18.f, 0.f, 10.f ) } ); // 西
	spawn_enemy( Vector( 18.f, 0.f, -8.f ),
		{ Vector( 18.f, 0.f, -8.f ), Vector( 18.f, 0.f, 10.f ) } ); // 東
	// 屋上パトロール（北チェーン。橋を渡る）
	spawn_enemy( Vector( -4.f, 8.f, 16.f ),
		{ Vector( -4.f, 8.f, 16.f ), Vector( 4.f, 8.f, 16.f ) } );

	// 対空（上空・広場を見張る）。塔へ飛んで登る空路と、屋上への接近空路を潰す。
	spawn_enemy( Vector( 0.f, 0.f, -4.f ),
		{ Vector( -3.f, 0.f, -4.f ), Vector( 3.f, 0.f, -4.f ) }, EnemyKind::AntiAir ); // 塔の南＝登り空路の直下
	spawn_enemy( Vector( 0.f, 0.f, 10.f ),
		{ Vector( -3.f, 0.f, 10.f ), Vector( 3.f, 0.f, 10.f ) }, EnemyKind::AntiAir ); // 北チェーンへの接近空路
	spawn_enemy( Vector( -18.f, 0.f, 2.f ),
		{ Vector( -20.f, 0.f, 2.f ), Vector( -16.f, 0.f, 2.f ) }, EnemyKind::AntiAir ); // 西の中層 E 上空

	// --- 目標（各高さ・各隅にばらまく。飛ばないと届かない屋上を多めに） ---
	target_points_ = {
		Vector(   0.f, 15.6f,   4.f ),  // 塔の屋上（最高所・marquee）
		Vector( -20.f,  0.6f, -18.f ),  // 地上（南西の隅）
		Vector(  20.f,  0.6f, -18.f ),  // 地上（南東の隅）
		Vector(   0.f,  0.6f,  24.f ),  // 地上（北の外）
		Vector( -12.f,  6.6f,  16.f ),  // A 屋上
		Vector(  -4.f,  8.6f,  16.f ),  // B 屋上
		Vector(   4.f,  8.6f,  16.f ),  // C 屋上
		Vector(  12.f,  6.6f,  16.f ),  // D 屋上
		Vector(   0.f,  9.6f, -16.f ),  // I 屋上（南の中層）
		Vector( -13.f,  6.6f, -12.f ),  // G 屋上
		Vector(  13.f,  6.6f, -12.f ),  // H 屋上
		Vector( -18.f,  5.6f,   2.f ),  // E 屋上
		Vector(  18.f,  5.6f,   2.f ),  // F 屋上
		Vector( -22.f,  4.6f,  18.f ),  // L 屋上（北西隅）
		Vector(  22.f,  4.6f,  18.f ),  // M 屋上（北東隅）
	};
}

void EnemyAiTestScene::build_stage_chase()
{
	const auto layout = chase_stage::make_layout();

	auto to_vector = [] ( const chase_stage::Point& p ) { return Vector( p.x, p.y, p.z ); };

	nav_ground_half_ = chase_stage::inner_half;    // 敵は外壁の外へ出ない
	player_spawn_ = to_vector( layout.spawn );
	player_transform_->transform.set_position( player_spawn_ );
	player_start_yaw_ = layout.spawn_yaw;
	player_start_pitch_ = layout.spawn_pitch;
	item_position_ = to_vector( layout.item );

	get_graphics_manager()->set_sky_box( "sky-box-3" );

	// 地面。元の地面のモデルは、このステージでは作っていない
	spawn_surface_box( Vector( 0.f, -0.5f, 0.f ), Vector( 40.f, 0.5f, 40.f ), chase_stage::Paint::Doorway, chase_stage::Skin::Auto, false );
	if ( auto* shader = get_graphics_manager()->resolve_shader( cloned_shaders_.back() ) )
	{
		auto* texture = get_graphics_manager()->load_texture( "media/texture/chase/ground.jpg" );
		shader->set_texture_at( 0, texture );
		shader->set_texture_at( 1, texture );
		shader->set_color( "color", Color::White );
		shader->set_float( "tile", 3.2f );
	}

	for ( const auto& b : layout.blocks )
	{
		const Vector center( ( b.rect.min_x + b.rect.max_x ) * 0.5f, ( b.bottom + b.top ) * 0.5f, ( b.rect.min_z + b.rect.max_z ) * 0.5f );
		const Vector half(   ( b.rect.max_x - b.rect.min_x ) * 0.5f, ( b.top - b.bottom ) * 0.5f, ( b.rect.max_z - b.rect.min_z ) * 0.5f );

		if ( ! b.is_visible )
		{
			// 当たりだけ
			auto* e = get_entity_manager()->create_entity();
			auto* t = e->add_component< TransformComponent >();
			t->transform.set_identity();
			t->transform.set_position( center );
			auto* rb = e->add_component< RigidBodyComponent >();
			rb->shape_type = RigidBodyShapeType::Box;
			rb->shape_size = half;
			rb->mass = 0.f;
			continue;
		}

		auto* box = spawn_surface_box( center, half, b.paint, b.skin, b.is_solid );

		// 隠れ場所の部品は、見ているときに光らせる
		for ( std::size_t i = 0; i < layout.hideouts.size() && b.paint == chase_stage::Paint::Hideout; ++i )
		{
			if ( layout.hideouts[ i ].rect.contains( center.x(), center.z(), 0.05f ) ) { glow_parts_.push_back( { 1 + chase_enemy_count + i, box, cloned_shaders_.back(), surface_color_ } ); }
		}

		// 屋根や入口の上の壁は navmesh に渡さない（渡すと、その下の床が歩けなくなる）
		if ( b.blocks_path ) { obstacles_.push_back( { center, half } ); }
		else if ( b.is_solid && b.is_visible && b.bottom >= 3.f ) { nav_roofs_.push_back( { center, half } ); }    // 建物の屋根・煙突・踏み台
	}

	glow_.assign( 1 + chase_enemy_count + layout.hideouts.size(), 0.f );
	glow_parts_.push_back( { 0, target_, item_shader_, Color( 1.f, 0.85f, 0.1f, 1.f ) } );

	chase_layout_traps_ = layout.traps;
	chase_hideouts_ = layout.hideouts;
	chase_planks_ = layout.planks;
	noisy_floors_ = layout.noisy_floors;
	stairs_ = layout.stairs;
	sentry_area_  = layout.sentry_area;
	sentry_posts_ = layout.sentry_posts;
	for ( const auto& p : layout.planks )
	{
		// 両端を屋根に少し載せる（当たりは配置の、描かない細かい段）
		const bool along_x = std::abs( p.high.x - p.low.x ) > std::abs( p.high.z - p.low.z );
		spawn_beam( p.low, p.high, along_x ? p.rect.max_z - p.rect.min_z : p.rect.max_x - p.rect.min_x, 0.09f, 0.3f, chase_stage::Paint::Doorway );
	}
	for ( const auto& r : layout.rails ) { spawn_beam( r.low, r.high, r.width, r.thickness, r.over, chase_stage::Paint::Iron ); }

	fps_player_->fly_enabled  = chase_uses_jet;
	fps_player_->jump_impulse = chase_jump_impulse;
	player_->get_component< RigidBodyComponent >()->friction = 0.f;    // 壁に向かって進み続けても、空中で張り付かない
	for ( const auto& p : layout.lookouts ) { chase_lookouts_.push_back( to_vector( p ) ); }
	for ( const auto& p : layout.roof_lookouts ) { roof_lookouts_.push_back( to_vector( p ) ); }
	for ( const auto& p : layout.climbs )
	{
		core::nav::OffMeshLink link{ to_vector( p.high ), to_vector( p.low ) };
		link.bidirectional = p.kind != chase_stage::Climb::Kind::Drop;
		nav_links_.push_back( link );
		enemy_crossings_.push_back( { link.start, link.end, p.kind != chase_stage::Climb::Kind::Walk, p.via ? std::optional< Vector >( to_vector( * p.via ) ) : std::nullopt } );
	}

	for ( const auto& b : layout.trap_marks )
	{
		const Vector half( ( b.rect.max_x - b.rect.min_x ) * 0.5f, ( b.top - b.bottom ) * 0.5f, ( b.rect.max_z - b.rect.min_z ) * 0.5f );
		const Vector bottom( ( b.rect.min_x + b.rect.max_x ) * 0.5f, b.bottom, ( b.rect.min_z + b.rect.max_z ) * 0.5f );
		trap_mark_positions_.push_back( bottom );
		trap_marks_.push_back( spawn_solid_box( bottom + Vector( 0.f, half.y(), 0.f ), half, Color( 1.f, 0.12f, 0.08f, 1.f ), nullptr, false ) );
	}

	thrown_ = spawn_solid_box( Vector( 0.f, -1000.f, 0.f ), Vector( 0.12f, 0.12f, 0.12f ), Color( 1.f, 0.7f, 0.2f, 1.f ), nullptr, false );
	gate_closed_.assign( layout.gates.size(), false );
	gate_shift_.assign( layout.gates.size(), 0.f );

	// 門の扉。普段は地下へ退避しておき、盗まれたら門の位置へ動かす
	for ( const auto& door : layout.gate_doors )
	{
		const auto& g = door.rect;
		const Vector half( ( g.max_x - g.min_x ) * 0.5f, door.top * 0.5f, ( g.max_z - g.min_z ) * 0.5f );
		const Vector bottom( ( g.min_x + g.max_x ) * 0.5f, 0.f, ( g.min_z + g.max_z ) * 0.5f );

		gate_door_positions_.push_back( bottom );
		gate_doors_.push_back( spawn_surface_box( bottom + Vector( 0.f, half.y() - 1000.f, 0.f ), half, chase_stage::Paint::GateDoor, chase_stage::Skin::Auto, true ) );
	}

	for ( const auto& p : layout.patrol ) { chase_patrol_.push_back( to_vector( p ) ); }

	// 路地を巡回する敵と、屋根の見張り。見る所が違うので、2 体とも見ていない時間ができる
	add_chase_enemy( chase_patrol_.front(), false );
	add_chase_enemy( to_vector( sentry_posts_.front().position ), true );
}

core::graphics::ShaderHandle EnemyAiTestScene::set_box_texture( core::ecs::Entity& entity, const char* side, const char* top )
{
	auto* graphics = get_graphics_manager();
	auto* model  = graphics->clone_model( graphics->load_model( "box-1x1x1" ) );
	auto* shader = graphics->clone_shader( graphics->get_shader( "box_surface" ) );
	shader->set_texture_at( 0, graphics->load_texture( ( string_t( "media/texture/chase/" ) + side + ".jpg" ).c_str() ) );
	shader->set_texture_at( 1, graphics->load_texture( ( string_t( "media/texture/chase/" ) + top + ".jpg" ).c_str() ) );
	shader->set_float( "fit", 2.f );    // 1 面に 1 枚
	model->set_shader_at( 0, shader );
	remember_clone( model, shader );
	entity.get_component< ModelComponent >()->model = graphics->get_model_handle( model );
	return graphics->get_shader_handle_of( shader );
}

void EnemyAiTestScene::add_chase_enemy( const Vector& start, bool is_sentry )
{
	const std::size_t index = chase_enemies_.size();
	spawn_enemy( start, is_sentry ? std::vector< Vector >() : chase_patrol_ );

	auto* alert = enemies_.back()->get_component< blue_sky::ecs::AlertComponent >();
	alert->decay_per_sec = 0.2f;     // 既定（0.3）より、あきらめるのを遅くする
	alert->gain_per_sec  = 1.25f;    // 既定（1.5）より、気づかれるまでの猶予を長くする

	chase_enemies_.push_back( { start, start } );
	auto& c = chase_enemies_.back();
	c.is_sentry = is_sentry;
	auto* patrol = enemies_.back()->get_component< blue_sky::ecs::PatrolComponent >();
	patrol->is_stationed  = is_sentry;
	patrol->keeps_to_path = true;
	patrol->crossings     = enemy_crossings_;

	// 胴（働きかけられるときに光らせるので、シェーダーを覚えておく）
	c.shader = set_box_texture( * enemies_.back(), "robot-body", "robot-plain" );
	enemies_.back()->get_component< TransformComponent >()->scale = chase_body_size;
	glow_parts_.push_back( { 1 + index, enemies_.back(), c.shader, Color::White } );
	build_chase_body( index );
}

void EnemyAiTestScene::spawn_beam( const chase_stage::Point& from, const chase_stage::Point& to_point, float width, float thickness, float over, chase_stage::Paint paint )
{
	const Vector low( from.x, from.y, from.z ), high( to_point.x, to_point.y, to_point.z );
	const Vector to = high - low;
	const float  run = std::hypot( to.x(), to.z() );
	const float  yaw = std::atan2( to.x(), to.z() ), pitch = - std::atan2( to.y(), run );

	auto* e = spawn_surface_box( Vector( 0.f, 0.f, 0.f ), Vector( width * 0.5f, thickness * 0.5f, to.length() * 0.5f + over ), paint, chase_stage::Skin::Auto, false );
	auto* transform = e->get_component< TransformComponent >();
	core::math::Quaternion q;
	q.set_yaw_pitch_roll( yaw, pitch, 0.f );
	const Vector up( std::sin( pitch ) * std::sin( yaw ), std::cos( pitch ), std::sin( pitch ) * std::cos( yaw ) );
	transform->transform.set_rotation( q );
	transform->transform.set_position( ( low + high ) * 0.5f + Vector( 0.f, 0.03f, 0.f ) - up * thickness );
}

void EnemyAiTestScene::stop_enemy_sound( const char* name, std::size_t index )
{
	const string_t sound = get_enemy_sound( name, index );
	if ( auto* s = resolve( get_sound_manager()->get_sound_handle( sound.c_str() ), sound.c_str() ) ) { s->stop(); }
}

void EnemyAiTestScene::load_chase_sounds()
{
	// 追いかけっこの音は、すべてこのステージのために作ったもの（tools/chase_assets/make_chase_assets.py）
	auto* sm = get_sound_manager();

	// 自分
	for ( const char* floor : { "stone", "roof", "iron" } )
	{
		for ( const char* number : { "-1", "-2", "-3" } ) { const string_t name = string_t( "step-" ) + floor + number; sm->load( name.c_str(), ( "chase-" + name ).c_str() ); }
	}
	sm->load( "plate",       "chase-plate" );       // 鉄板を踏んだ
	sm->load( "creak",       "chase-creak" );       // 板の上を歩いた
	sm->load( "jump",        "chase-jump" );
	sm->load( "land",        "chase-land" );
	sm->load( "hit",         "chase-hurt" );        // 高い所から落ちて、けがをした
	for ( const char* name : { "breath-1", "breath-2", "breath-hard-1", "breath-hard-2" } ) { sm->load( name, ( string_t( "chase-" ) + name ).c_str() ); }    // 走って息が上がった・息が切れた
	sm->load( "crouch",      "chase-crouch" );      // しゃがむ・立つ
	sm->load( "down",        "chase-down" );        // 倒れた・捕まった
	sm->load( "shot-hit",    "chase-gun-hit" );     // 自分に当たった
	sm->load( "shot-miss",   "chase-gun-miss" );    // 耳もとをかすめて、後ろの壁で跳ねた
	sm->load( "pickup",      "chase-steal" );       // 品物を盗んだ
	sm->load( "clear",       "chase-escape" );      // 逃げ切った

	// 道具
	sm->load( "select",      "chase-select" );
	sm->load( "throw",       "chase-throw" );
	sm->load( "umbrella",    "chase-umbrella" );
	for ( const char* name : { "binoculars-up", "binoculars-down", "binoculars-zoom" } ) { sm->load( name, ( string_t( "chase-" ) + name ).c_str() ); }
	sm->load_3d_sound( "firework", "chase-firework" );
	sm->load_3d_sound( "smoke",    "chase-smoke" );

	// 町の仕掛け
	sm->load_3d_sound( "alarm",    "chase-alarm" ); // 警報（気づかれた所・触れた仕掛けの位置）
	sm->load( "gate-close",  "chase-gate-close" );
	sm->load( "gate-open",   "chase-gate-open" );
	sm->load( "hide-locker", "chase-hide-metal" );  // ゴミ箱・車・トタン板の出入り
	sm->load( "hide-boxes",  "chase-hide-boxes" );  // 段ボールの束の出入り

	// ロボット。敵ごとに別の音として読む（同じ名前だと、2 体目が鳴らしたときに 1 体目の音が切れる）
	sm->load_3d_sound( "neutralize", "chase-robot-down" );
	for ( std::size_t i = 0; i < chase_enemy_count; ++i )
	{
		auto load = [&] ( const char* name, const string_t& file ) { sm->load_3d_sound( get_enemy_sound( name, i ).c_str(), file.c_str() ); };
		load( "step1",   "chase-robot-step-1" );
		load( "step2",   "chase-robot-step-2" );
		load( "chasing", "chase-robot-run" );       // 追ってきている間、敵の位置から鳴り続ける
		load( "aim",     "chase-gun-aim" );         // 構える : 腕が上がるにつれて高くなり、こちらを向ききると「カチッ」
		load( "unaim",   "chase-gun-lost" );        // 狙えなくなった : うなりが下がって、力が抜ける
		load( "shot",    "chase-gun-shot" );
		for ( const char* name : { "rapid1", "rapid2", "rapid3" } ) { load( name, "chase-gun-rapid" ); }    // 連射。順に鳴らして、前の弾の響きを切らない

		// 独り言 : 0 番（路地）は低い声、1 番（屋根の見張り）は高い声
		for ( const char* line : { "calm-1", "calm-2", "what", "where", "comeout", "found", "wait", "escape", "lost", "giveup", "mistake", "stolen", "caught", "reboot" } )
		{
			load( line, string_t( "chase-voice-" ) + ( i == 0 ? "a-" : "b-" ) + line );
		}
	}
}

void EnemyAiTestScene::play_sound_at_volume( const char* name, float volume )
{
	if ( auto* s = resolve( get_sound_manager()->get_sound_handle( name ), name ) ) { s->set_volume( volume ); s->play( false ); }
}

void EnemyAiTestScene::play_footstep( float volume )
{
	// 立っている所で音が変わる : 鉄の階段・屋根・敷石（板と鉄板は update_chase_item が鳴らす）
	const Vector p = player_transform_->transform.get_position();
	const bool is_on_stairs = p.y() > 0.05f && std::any_of( stairs_.begin(), stairs_.end(), [&] ( const chase_stage::Rect& r ) { return r.contains( p.x(), p.z(), 0.1f ); } );
	foot_count_ = ( foot_count_ + 1 ) % 3;
	const string_t name = string_t( is_on_stairs ? "step-iron-" : p.y() > 2.f ? "step-roof-" : "step-stone-" ) + std::to_string( foot_count_ + 1 );
	play_sound_at_volume( name.c_str(), volume );
}

void EnemyAiTestScene::say( std::size_t index, const char* line )
{
	auto& c = chase_enemies_[ index ];
	if ( ! c.voice.empty() ) { stop_enemy_sound( c.voice.c_str(), index ); }

	c.voice = line;
	c.talk_timer = std::uniform_real_distribution< float >( 0.8f, 1.2f )( shot_random_ );    // 次までの長さは update_enemy_voice が、状態に合わせて足す
	quiet_timer_ = 1.6f;
	play_sound_3d( get_enemy_sound( line, index ).c_str(), enemies_[ index ]->get_component< TransformComponent >()->transform.get_position() + Vector( 0.f, 1.4f, 0.f ) );
}

void EnemyAiTestScene::update_enemy_voice( std::size_t index )
{
	auto& c = chase_enemies_[ index ];
	const auto* perception = enemies_[ index ]->get_component< blue_sky::ecs::PerceptionComponent >();
	const auto  state = enemies_[ index ]->get_component< blue_sky::ecs::AlertComponent >()->state;

	// 歩きながら話すので、声の位置も敵についていく
	if ( ! c.voice.empty() )
	{
		const string_t name = get_enemy_sound( c.voice.c_str(), index );
		const Vector p = enemies_[ index ]->get_component< TransformComponent >()->transform.get_position();
		if ( auto* s = resolve( get_sound_manager()->get_sound_handle( name.c_str() ), name.c_str() ) ) { s->set_3d_position( p.x(), p.y() + 1.4f, p.z() ); }
	}

	if ( perception->downed ) { c.talk_timer = 3.f; return; }

	// 間は、落ち着いているほど長い。もう 1 体がしゃべっている間は待つ
	const float interval = state == ai::AlertState::Alarmed ? 3.6f : state == ai::AlertState::Searching ? 4.2f : state == ai::AlertState::Suspicious ? 6.f : 15.f;
	c.talk_timer -= get_time_manager()->get_delta_time() / interval;
	if ( c.talk_timer > 0.f || quiet_timer_ > 0.f || c.is_aiming ) { return; }

	const bool is_second = ++c.talk_count % 2 == 0;
	switch ( state )
	{
	case ai::AlertState::Alarmed:    say( index, is_second ? "escape" : "wait" ); break;
	case ai::AlertState::Searching:  say( index, is_second ? "comeout" : "where" ); break;
	case ai::AlertState::Suspicious: say( index, "what" ); break;
	default:                         say( index, is_second ? "calm-2" : "calm-1" ); break;
	}
}

EnemyAiTestScene::~EnemyAiTestScene()
{
	if ( stage_kind_ == StageKind::Chase )
	{
		for ( std::size_t i = 0; i < chase_enemies_.size(); ++i ) { stop_enemy_sound( "chasing", i ); }
		get_graphics_manager()->unset_sky_box();
	}

	// 複製したモデルとシェーダーを解放する（解放はシーンの切り替えの flush_releases。
	// 以前（元のブランチ）は解放せず、このシーンに入るたびにモデル・シェーダーが約 100 ずつ溜まった）
	for ( auto h : cloned_shaders_ )
	{
		if ( auto* s = get_graphics_manager()->resolve_shader( h ) )
		{
			get_graphics_manager()->destroy_shader( s );
		}
	}

	for ( auto h : cloned_models_ )
	{
		if ( auto* m = get_graphics_manager()->resolve_model( h ) )
		{
			get_graphics_manager()->release_model( m );
		}
	}
}

void EnemyAiTestScene::remember_clone( core::graphics::Model* model, core::graphics::Shader* shader )
{
	cloned_models_.push_back( get_graphics_manager()->get_model_handle( model ) );
	cloned_shaders_.push_back( get_graphics_manager()->get_shader_handle_of( shader ) );
}

void EnemyAiTestScene::place_target()
{
	if ( ! target_ || target_points_.empty() )
	{
		return;
	}
	const Vector p = target_points_[ current_target_ % target_points_.size() ];
	// box-1x1x1 は底面原点。scale 0.5 で高さ 0.5 なので、中心を p に合わせるには底を 0.25 下げる。
	if ( auto* t = target_->get_component< TransformComponent >() )
	{
		t->transform.set_position( Vector( p.x(), p.y() - 0.25f, p.z() ) );
	}
}

void EnemyAiTestScene::update_target()
{
	if ( ! target_ || target_points_.empty() )
	{
		return;
	}
	const float dt = get_time_manager()->get_delta_time();

	// 視認性のためゆっくり回転（クリア後も回し続けてよいが、位置は地下へ退避済み）
	target_spin_ += dt * 1.5f;
	if ( auto* t = target_->get_component< TransformComponent >() )
	{
		core::math::Quaternion q;
		q.set_yaw_pitch_roll( target_spin_, 0.f, 0.f );
		t->transform.set_rotation( q );
	}

	if ( cleared_ )
	{
		return;
	}

	// 収集判定: プレイヤーが目標の中心へ十分近づいたら +1 して次の要所へ
	const Vector ppos = player_transform_->transform.get_position();
	const Vector tp   = target_points_[ current_target_ % target_points_.size() ];
	if ( ( tp - ppos ).length() <= 1.6f )
	{
		++score_;
		play_sound( "pickup" );   // 目標収集

		// 拾い物で消費アイテムを補給（doc/動詞とゲームシステム.md 7章「安全な探索＝補給」）
		umbrella_count_ = ( std::min )( umbrella_max_, umbrella_count_ + 1 );
		if ( score_ >= 30 )
		{
			cleared_ = true;
			play_sound( "clear" );   // クリア
			if ( auto* t = target_->get_component< TransformComponent >() )
			{
				t->transform.set_position( Vector( 0.f, -1000.f, 0.f ) ); // クリア: 目標を隠す
			}
			return;
		}
		current_target_ = ( current_target_ + 1 ) % target_points_.size();
		place_target();
	}
}

void EnemyAiTestScene::spawn_enemy( const Vector& start, const std::vector< Vector >& waypoints, EnemyKind kind )
{
	const bool anti_air = ( kind == EnemyKind::AntiAir );

	auto* e = get_entity_manager()->create_entity();

	auto* t = e->add_component< TransformComponent >();
	t->transform.set_identity();
	t->transform.set_position( start );

	// 見た目（プレースホルダの箱＝ロボット）。対空は一目で見分けられるよう青緑に着色する。
	e->add_component< RenderComponent >();
	auto* m = e->add_component< ModelComponent >();
	if ( anti_air )
	{
		auto* model  = get_graphics_manager()->clone_model( get_graphics_manager()->load_model( "box-1x1x1" ) );
		auto* shader = get_graphics_manager()->clone_shader( get_graphics_manager()->get_shader( "lit_unicolor" ) );
		shader->set_color( "color", Color( 0.15f, 0.65f, 0.78f, 1.f ) );
		model->set_shader_at( 0, shader );
		remember_clone( model, shader );
		m->model = get_graphics_manager()->get_model_handle( model );
	}
	else
	{
		m->model = get_graphics_manager()->get_model_handle( get_graphics_manager()->load_model( "box-1x1x1" ) );
	}

	auto* perception = e->add_component< blue_sky::ecs::PerceptionComponent >();
	perception->eye_height = 1.0f;
	if ( anti_air )
	{
		// 対空: 上方を広く見る（70deg）。ただし真上（70deg 超）は死角＝直上を抜ければ通れる。
		// 引き換えに水平は狭く（45deg）＝地上での正面の脅威は歩行ロボより小さい。
		perception->cone.view_distance       = 26.f;
		perception->cone.horizontal_half_fov = 0.7854f; // 45deg
		perception->cone.vertical_up_limit   = 1.2217f; // 70deg
	}
	else
	{
		perception->cone.view_distance       = 18.f;
		perception->cone.horizontal_half_fov = 1.0472f; // 60deg
		perception->cone.vertical_up_limit   = 0.3491f; // 20deg
	}

	e->add_component< blue_sky::ecs::AlertComponent >();

	auto* patrol = e->add_component< blue_sky::ecs::PatrolComponent >();
	patrol->waypoints = waypoints;
	patrol->move_speed = anti_air ? 1.2f : 2.5f;  // 対空はゆっくり空を見張る

	enemies_.push_back( e );
	enemy_kinds_.push_back( kind );
}

core::ecs::Entity* EnemyAiTestScene::spawn_solid_box( const Vector& center, const Vector& half, const Color& color, const char_t* texture_path, bool is_solid )
{
	auto* e = get_entity_manager()->create_entity();

	auto* t = e->add_component< TransformComponent >();
	t->transform.set_identity();
	// box-1x1x1 は底面が原点(y∈[0,1])。中心が center に来るよう底を下げて置く。
	t->transform.set_position( Vector( center.x(), center.y() - half.y(), center.z() ) );
	t->scale = half * 2.f; // box-1x1x1（1辺1）を 2*half に拡大 → 直方体

	e->add_component< RenderComponent >();
	auto* m = e->add_component< ModelComponent >();
	auto* model = get_graphics_manager()->clone_model( get_graphics_manager()->load_model( "box-1x1x1" ) );
	if ( texture_path )
	{
		// lit（テクスチャ×面陰影）。各面 UV 0..1 なので、ビル1棟の外壁を1枚にした
		// facade 画像を貼ると面いっぱいに窓付き外壁が出る。load_texture はパスでキャッシュ。
		auto* shader = get_graphics_manager()->clone_shader( get_graphics_manager()->get_shader( "lit" ) );
		shader->set_texture_at( 0, get_graphics_manager()->load_texture( texture_path ) );
		model->set_shader_at( 0, shader );
		remember_clone( model, shader );
	}
	else
	{
		auto* shader = get_graphics_manager()->clone_shader( get_graphics_manager()->get_shader( "lit_unicolor" ) ); // 単色＋面陰影
		shader->set_color( "color", color );
		model->set_shader_at( 0, shader );
		remember_clone( model, shader );
	}
	m->model = get_graphics_manager()->get_model_handle( model );

	if ( ! is_solid )
	{
		return e;
	}

	// 静的コリジョン。transform を底へ下げたぶん offset で中心を center に戻す。
	auto* rb = e->add_component< RigidBodyComponent >();
	rb->shape_type = RigidBodyShapeType::Box;
	rb->shape_size = half;
	rb->offset = Vector( 0.f, half.y(), 0.f );
	rb->mass = 0.f;

	return e;
}

void EnemyAiTestScene::add_stairs( const Vector& low, const Vector& high, float width, const Color& color )
{
	// 見た目/当たり: 低い側→高い側を段状のソリッドボックスで敷く（各段は下端から踏み面まで）。
	// 上り/下りどちらの向きで呼ばれても正しく積むため、y で低い方(lo)・高い方(hi)に並べ替える。
	// （並べ替えないと下り呼び出しで段の高さが負になり、箱が反転＝法線裏返りして表示が壊れる）
	const Vector& lo = ( low.y() <= high.y() ) ? low : high;
	const Vector& hi = ( low.y() <= high.y() ) ? high : low;

	const float dx = hi.x() - lo.x();
	const float dz = hi.z() - lo.z();
	const float H  = hi.y() - lo.y();                 // 常に >= 0
	const bool  along_x = std::abs( dx ) >= std::abs( dz );
	const float L   = along_x ? std::abs( dx ) : std::abs( dz );
	const float sgn = along_x ? ( dx >= 0.f ? 1.f : -1.f ) : ( dz >= 0.f ? 1.f : -1.f );
	const int   N   = std::max( 4, static_cast< int >( std::round( H / 0.25f ) ) );  // 蹴上げ ~0.25m

	for ( int i = 0; i < N; ++i )
	{
		const float tread_h = lo.y() + H * static_cast< float >( i + 1 ) / N;   // その段の踏み面高さ
		const float t       = ( static_cast< float >( i ) + 0.5f ) / N;         // run 上の中心
		float cx = lo.x(), cz = lo.z(), hx, hz;
		if ( along_x ) { cx = lo.x() + sgn * L * t; hx = L / ( 2.f * N ); hz = width * 0.5f; }
		else           { cz = lo.z() + sgn * L * t; hz = L / ( 2.f * N ); hx = width * 0.5f; }
		// 底を下端より少し下へ埋めて、屋上/地面の上面との Z ファイティングを避ける。
		const float bottom = lo.y() - 0.06f;
		const float cy = ( bottom + tread_h ) * 0.5f;
		const float hy = ( tread_h - bottom ) * 0.5f;   // 常に > 0（反転しない）
		spawn_solid_box( Vector( cx, cy, cz ), Vector( hx, hy, hz ), color );
	}

	// 見た目の階段は lo→hi（縁と縁＝gap）だけを占める。オフメッシュ接続の端点は
	// その外側（各歩行面の内側）へ inset して置く＝屋上に乗り上げず連結だけ確保する。
	const float hlen = std::sqrt( dx * dx + dz * dz );
	const Vector dir = ( hlen > 1e-4f ) ? Vector( dx / hlen, 0.f, dz / hlen ) : Vector( 0.f, 0.f, 1.f );
	const float inset = 1.0f;
	const Vector link_lo( lo.x() - dir.x() * inset, lo.y(), lo.z() - dir.z() * inset );
	const Vector link_hi( hi.x() + dir.x() * inset, hi.y(), hi.z() + dir.z() * inset );
	nav_links_.push_back( { link_lo, link_hi, 0.8f, true } );
}

void EnemyAiTestScene::add_bridge( const Vector& a, const Vector& b, float width, const Color& color )
{
	// 見た目/当たり: a→b（屋上の縁と縁＝gap）だけを跨ぐ薄い水平スラブ。屋上には乗せない。
	const float dx = b.x() - a.x();
	const float dz = b.z() - a.z();
	const bool  along_x = std::abs( dx ) >= std::abs( dz );
	const float L  = along_x ? std::abs( dx ) : std::abs( dz );
	const float cx = ( a.x() + b.x() ) * 0.5f;
	const float cz = ( a.z() + b.z() ) * 0.5f;
	const float hy = 0.15f;
	const float hx = along_x ? L * 0.5f : width * 0.5f;
	const float hz = along_x ? width * 0.5f : L * 0.5f;
	// 上面を屋上より少し上（+0.04）にして Z ファイティングを避ける。
	const float top = a.y() + 0.04f;
	spawn_solid_box( Vector( cx, top - hy, cz ), Vector( hx, hy, hz ), color );

	// 手すり（両脇の低い壁）。橋の縁に沿って立て、落下防止＋視線を部分的に遮る（当たり＋LOS 遮蔽）。
	const float rail_h = 0.5f, rail_t = 0.07f;
	if ( along_x )
	{
		spawn_solid_box( Vector( cx, a.y() + rail_h * 0.5f, cz + width * 0.5f ), Vector( hx, rail_h * 0.5f, rail_t ), color );
		spawn_solid_box( Vector( cx, a.y() + rail_h * 0.5f, cz - width * 0.5f ), Vector( hx, rail_h * 0.5f, rail_t ), color );
	}
	else
	{
		spawn_solid_box( Vector( cx + width * 0.5f, a.y() + rail_h * 0.5f, cz ), Vector( rail_t, rail_h * 0.5f, hz ), color );
		spawn_solid_box( Vector( cx - width * 0.5f, a.y() + rail_h * 0.5f, cz ), Vector( rail_t, rail_h * 0.5f, hz ), color );
	}

	// オフメッシュ接続の端点は縁の外側（各屋上の内側）へ inset して置く＝屋上に乗せず連結を確保。
	const float hlen = std::sqrt( dx * dx + dz * dz );
	const Vector dir = ( hlen > 1e-4f ) ? Vector( dx / hlen, 0.f, dz / hlen ) : Vector( 1.f, 0.f, 0.f );
	const float inset = 1.0f;
	const Vector link_a( a.x() - dir.x() * inset, a.y(), a.z() - dir.z() * inset );
	const Vector link_b( b.x() + dir.x() * inset, b.y(), b.z() + dir.z() * inset );
	nav_links_.push_back( { link_a, link_b, 0.9f, true } );
}

void EnemyAiTestScene::build_navmesh()
{
	// 歩行ジオメトリを三角形で組む: 地面の広い矩形 ＋ 建物ボックス（障害物）
	std::vector< float > verts;
	std::vector< int >   tris;

	auto add_vertex = [&]( float x, float y, float z ) -> int
	{
		const int idx = static_cast< int >( verts.size() / 3 );
		verts.push_back( x ); verts.push_back( y ); verts.push_back( z );
		return idx;
	};
	auto add_tri = [&]( int a, int b, int c )
	{
		tris.push_back( a ); tris.push_back( b ); tris.push_back( c );
	};

	// 地面（-half..half, y=0）。上向き法線になる巻き順。範囲はステージの広さに合わせる。
	{
		const float g = nav_ground_half_;
		const int v0 = add_vertex( -g, 0.f, -g );
		const int v1 = add_vertex(  g, 0.f, -g );
		const int v2 = add_vertex(  g, 0.f,  g );
		const int v3 = add_vertex( -g, 0.f,  g );
		add_tri( v0, v2, v1 );
		add_tri( v0, v3, v2 );
	}

	// 建物（障害物）: 各接地位置に 4×5×4 のボックスを地面から立てる → 足元が navmesh の穴になる
	auto add_box = [&]( float cx, float cz, float hx, float hz, float top, float bottom = 0.05f )
	{
		const float x0 = cx - hx, x1 = cx + hx, z0 = cz - hz, z1 = cz + hz, y0 = bottom, y1 = top;
		const int b0 = add_vertex( x0, y0, z0 ), b1 = add_vertex( x1, y0, z0 ), b2 = add_vertex( x1, y0, z1 ), b3 = add_vertex( x0, y0, z1 );
		const int t0 = add_vertex( x0, y1, z0 ), t1 = add_vertex( x1, y1, z0 ), t2 = add_vertex( x1, y1, z1 ), t3 = add_vertex( x0, y1, z1 );
		add_tri( b0, t0, t1 ); add_tri( b0, t1, b1 );  // 側面 -Z
		add_tri( b1, t1, t2 ); add_tri( b1, t2, b2 );  // 側面 +X
		add_tri( b2, t2, t3 ); add_tri( b2, t3, b3 );  // 側面 +Z
		add_tri( b3, t3, t0 ); add_tri( b3, t0, b0 );  // 側面 -X
		add_tri( t0, t2, t1 ); add_tri( t0, t3, t2 );  // 上面 +Y
	};
	for ( const auto& o : obstacles_ )
	{
		const float top = o.center.y() + o.half.y();
		add_box( o.center.x(), o.center.z(), o.half.x(), o.half.z(), top );

		// 箱の中は空洞として扱われ、床が歩ける所として残る。敵が壁の中へ入らないよう、1m ごとに床を張って埋める
		for ( float y = 1.f; stage_kind_ == StageKind::Chase && y < top - 0.5f; y += 1.f ) { add_box( o.center.x(), o.center.z(), o.half.x(), o.half.z(), y, y - 0.1f ); }
	}

	for ( const auto& o : nav_roofs_ )
	{
		add_box( o.center.x(), o.center.z(), o.half.x(), o.half.z(), o.center.y() + o.half.y(), o.center.y() - o.half.y() );
	}

	navmesh_ = std::make_unique< core::nav::NavMesh >();

	// コネクタ（階段/橋）のオフメッシュ接続で島（地上・各屋上）を橋渡しする。nav_links_ は
	// add_stairs / add_bridge が ctor で格納済み。傾斜面を navmesh に焼くとエロージョン/二重床で
	// 分断されるため、Detour のオフメッシュ接続（島を繋ぐ標準機能）で確実に連結する。
	// リンク端点はエロージョン後の歩行可能面の内側に置くこと（屋上端に置くと降下時に届かない）。
	navmesh_->set_off_mesh_links( nav_links_ );

	core::nav::NavMeshBuildConfig cfg;
	if ( stage_kind_ == StageKind::Chase ) { cfg.cell_size = 0.15f; }    // 幅 1.5m ほどのすき間も通れるようにする
	cfg.agent_radius = 0.5f;
	navmesh_->build( verts.data(), static_cast< int >( verts.size() / 3 ), tris.data(), static_cast< int >( tris.size() / 3 ), cfg );

	// 描画用にポリゴン辺をキャッシュ（追いかけっこでは出さない。隠れた中庭と道が、線で先に分かってしまうため）
	if ( stage_kind_ != StageKind::Chase )
	{
		navmesh_->debug_get_poly_edges( nav_edges_ );
	}

	// 敵に歩ける面を持たせる（以降は経路をたどる）
	for ( auto* e : enemies_ ) { e->get_component< blue_sky::ecs::PatrolComponent >()->navmesh = navmesh_.get(); }
}

void EnemyAiTestScene::update()
{
	Scene::update();

	get_fader()->update();	// Lua の start_fade_in・start_fade_out で決めたフェードを進める（以前は GraphicsManager::update）
	get_graphics_manager()->clear_debug_bullet();

	// 3D サウンドのリスナー＝プレイヤーの目。位置・向きを毎フレーム更新して commit。
	if ( player_transform_ && player_camera_ )
	{
		const Vector eye = player_transform_->transform.get_position() + player_camera_->eye_offset;
		const Vector fwd = player_transform_->transform.forward();
		const Vector up  = player_transform_->transform.up();
		auto* sm = get_sound_manager();
		sm->set_listener_position( core::Vector3( eye.x(), eye.y(), eye.z() ) );
		sm->set_listener_orientation( core::Vector3( fwd.x(), fwd.y(), fwd.z() ), core::Vector3( up.x(), up.y(), up.z() ) );
		sm->commit();
	}

	// プレイヤーの発音（R2/ダッシュ＝走行音）。敵は聴覚で拾う。
	if ( auto* pv = player_->get_component< blue_sky::ecs::PerceivableComponent >() )
	{
		pv->emitting_noise = stage_kind_ == StageKind::Chase ? stamina_.is_running : get_input()->press( core::input::Button::R2 );
		pv->noise_loudness = 1.5f;
	}

	// ジャンプ音（接地中に JUMP が押された瞬間。is_grounded は前フレーム値で十分）
	if ( fps_player_ && fps_player_->is_grounded && get_input()->push( core::input::Button::JUMP ) )
	{
		play_sound( "jump" );
	}

	if ( stage_kind_ == StageKind::Chase )
	{
		read_chase_input();
		if ( run_end_ != RunEnd::None ) { chase_input_ = {}; }
		apply_chase_input();
		update_throw();
	}

	update_firework();
	update_smoke();
	update_umbrella();   // 傘の開閉は FpsPlayerControlSystem が読むので System より前
	try_neutralize();
	update_target();
	if ( stage_kind_ == StageKind::Chase )
	{
		if ( run_end_ == RunEnd::None ) { update_chase_item(); }
		else                            { update_run_end(); }
		update_chase_view();
	}

	get_entity_manager()->update();

	if ( stage_kind_ == StageKind::Chase )
	{
		update_chase_visuals();
		if ( run_end_ != RunEnd::None )
		{
			draw_debug();
			return;    // 終わりの演出の間は、撃つ・捕まるなどを進めない
		}
		update_chase_enemies();
	}

	// 着地衝撃 → 落下ダメージ。衝撃は System が出すので System より後。
	update_fall_damage();

	// 視認中の敵から被弾（HP 減）。HP 0 でやられ。
	update_combat();

	// 警戒中の敵に接近されたら捕捉 → スポーンへ戻す
	check_caught();
	if ( caught_flash_ > 0.f )
	{
		caught_flash_ -= get_time_manager()->get_delta_time();
	}

	// clear の後・render_debug_bullet の前にコーン等を積む
	draw_debug();
}

void EnemyAiTestScene::check_caught()
{
	const Vector ppos = player_transform_->transform.get_position();
	constexpr float catch_radius = 1.8f;

	bool caught = false;
	for ( auto* e : enemies_ )
	{
		auto* alert = e->get_component< blue_sky::ecs::AlertComponent >();
		auto* et    = e->get_component< TransformComponent >();
		if ( ! alert || ! et || alert->state != ai::AlertState::Alarmed )
		{
			continue;
		}

		if ( stage_kind_ == StageKind::Chase )
		{
			if ( can_catch( * e ) ) { attacker_ = std::find( enemies_.begin(), enemies_.end(), e ) - enemies_.begin(); caught = true; break; }
			continue;
		}

		Vector d = et->transform.get_position() - ppos;
		d.set_y( 0.f );
		if ( d.length() <= catch_radius )
		{
			caught = true;
			break;
		}
	}

	if ( caught )
	{
		respawn_player();
	}
}

void EnemyAiTestScene::respawn_player()
{
	if ( run_end_ != RunEnd::None ) { return; }

	if ( stage_kind_ == StageKind::Chase )
	{
		const bool is_high = player_transform_->transform.get_position().y() > 2.f;
		const string_t cause = alarm_cause_.empty() ? "" : "　気づかれた理由 : " + alarm_cause_;
		caught_text_ = player_hp_ > 0.f ? "捕まった。" + cause : is_shot_down_ ? ( is_high ? "屋根の上で撃たれて倒れた。" : "撃たれて倒れた。" ) + cause : string_t( "高い所から落ちて倒れた。" );
		blue_sky::debug_log( string_t( "[追いかけっこ] " ) + ( has_item_ ? "盗んだ後 : " : "盗む前 : " ) + caught_text_ );
		play_sound( "down" );
		if ( player_hp_ > 0.f ) { say( attacker_, "caught" ); }
		begin_run_end( player_hp_ > 0.f ? RunEnd::Caught : RunEnd::Down );
		return;
	}

	reset_run();

	play_sound( "down" );        // やられ/捕捉
	caught_flash_  = stage_kind_ == StageKind::Chase ? 5.0f : 2.0f;    // 追いかけっこでは、理由を読む間だけ長く出す
	escaped_timer_ = 0.f;
}

void EnemyAiTestScene::reset_run()
{
	// プレイヤーを物理ボディごとスポーンへ戻す（剛体原点は offset ぶん上）
	// 剛体ごと戻し、落下の速度も消す（残すと落下死の直後に、その速度のまま着地してまた死ぬ）
	teleport_player( player_spawn_ );
	carried_   = nullptr;             // やられたら運搬中の死体は落とす
	player_hp_ = player_hp_max_;      // 体力全回復

	// ステージの最初に戻る＝落下・飛行・消費アイテムも開始時の状態へ
	if ( fps_player_ )
	{
		fps_player_->fall_speed     = 0.f;
		fps_player_->landing_impact = 0.f;
		fps_player_->umbrella_open  = false;
		fps_player_->fly_fuel       = fps_player_->fly_fuel_max;
	}
	umbrella_count_ = umbrella_start_;
	fall_flash_     = 0.f;
	any_alarmed_prev_ = false;   // 復帰後に再度発見されたらまたスティングが鳴るように

	// 敵の警戒を解く（全員 無警戒へ）
	for ( auto* e : enemies_ )
	{
		if ( auto* alert = e->get_component< blue_sky::ecs::AlertComponent >() )
		{
			alert->awareness    = 0.f;
			alert->state        = ai::AlertState::Unaware;
			alert->search_timer = 0.f;
		}
	}

	if ( stage_kind_ == StageKind::Chase ) { reset_chase(); }

	// 連続ポイントはリセットし、最初の要所からやり直し（クリア後は据え置き）
	if ( ! cleared_ )
	{
		score_ = 0;
		current_target_ = 0;
		place_target();
	}
}

void EnemyAiTestScene::update_combat()
{
	const float  dt   = get_time_manager()->get_delta_time();
	const Vector ppos = player_transform_->transform.get_position();

	enemy_fire_cd_.resize( enemies_.size(), 0.f );

	// 発見スティング: 誰も警報でない状態から誰かが Alarmed になった瞬間に一度だけ、
	// その敵の位置から鳴らす（＝どっちから見つかったか方向で分かる）。
	{
		core::ecs::Entity* alarmer = nullptr;
		for ( auto* e : enemies_ )
		{
			auto* a = e->get_component< blue_sky::ecs::AlertComponent >();
			if ( a && a->state == ai::AlertState::Alarmed ) { alarmer = e; break; }
		}
		const bool any_alarmed = ( alarmer != nullptr );
		if ( any_alarmed && ! any_alarmed_prev_ && stage_kind_ != StageKind::Chase )    // 追いかけっこは、敵が言葉で知らせる
		{
			auto* at = alarmer->get_component< TransformComponent >();
			if ( at )
			{
				play_sound_3d( "detected", at->transform.get_position() + Vector( 0.f, 1.0f, 0.f ) );
			}
			else
			{
				play_sound( "detected" );
			}
		}
		any_alarmed_prev_ = any_alarmed;
	}

	if ( stage_kind_ == StageKind::Chase )
	{
		update_chase_shooting();
		return;
	}

	// 現在プレイヤーを視認している警戒中(Alarmed)かつ射程内の敵が、一定間隔で射撃する。
	// 狙っている間はレーザー線を描き、発砲の瞬間に被弾（複数体で加算）。
	combat_tracers_.clear();
	bool targeted = false;
	for ( std::size_t i = 0; i < enemies_.size(); ++i )
	{
		auto* e     = enemies_[ i ];
		auto* alert = e->get_component< blue_sky::ecs::AlertComponent >();
		auto* perc  = e->get_component< blue_sky::ecs::PerceptionComponent >();
		auto* et    = e->get_component< TransformComponent >();
		if ( ! alert || ! perc || ! et || perc->downed )
		{
			continue;
		}

		Vector to = ppos - et->transform.get_position();
		const bool can_shoot =
			alert->state == ai::AlertState::Alarmed &&
			perc->target_visible &&
			to.length() <= perc->cone.view_distance;

		if ( ! can_shoot )
		{
			enemy_fire_cd_[ i ] = combat_fire_interval_ * 0.5f; // 再照準は少し溜めてから
			continue;
		}

		targeted = true;
		combat_tracers_.push_back( et->transform.get_position() + Vector( 0.f, perc->eye_height, 0.f ) );

		enemy_fire_cd_[ i ] -= dt;
		if ( enemy_fire_cd_[ i ] <= 0.f )
		{
			enemy_fire_cd_[ i ] = combat_fire_interval_;
			player_hp_ = ( std::max )( 0.f, player_hp_ - combat_shot_damage_ );
			hit_flash_ = 0.35f;
			play_sound( "hit" );   // 被弾
			if ( player_hp_ <= 0.f )
			{
				respawn_player();   // やられ → スポーンへ
				break;
			}
		}
	}

	// 誰にも狙われていなければ徐々に回復
	if ( ! targeted )
	{
		player_hp_ = ( std::min )( player_hp_max_, player_hp_ + combat_regen_ * dt );
	}

	if ( hit_flash_ > 0.f )
	{
		hit_flash_ -= dt;
	}
}

std::optional< core::math::Vector > EnemyAiTestScene::find_shot_target( const core::ecs::Entity& enemy ) const
{
	const auto* alert      = enemy.get_component< blue_sky::ecs::AlertComponent >();
	const auto* perception = enemy.get_component< blue_sky::ecs::PerceptionComponent >();
	const auto* transform  = enemy.get_component< TransformComponent >();

	if ( perception->downed || alert->state != ai::AlertState::Alarmed ) { return std::nullopt; }
	if ( player_->get_component< blue_sky::ecs::PerceivableComponent >()->is_hidden ) { return std::nullopt; }

	const Vector ppos  = player_transform_->transform.get_position();
	const Vector eye   = transform->transform.get_position() + Vector( 0.f, perception->eye_height, 0.f );
	const Vector chest = get_player_chest();
	const Vector to    = chest - eye;
	const float  distance = to.length();

	// すぐそばでは撃たず、捕まえに行く
	// （木箱の上などにいて手が届かないなら、すぐそばからでも撃つ）
	const bool is_in_reach = std::abs( ppos.y() - transform->transform.get_position().y() ) < 1.4f;
	if ( ( distance < 2.5f && is_in_reach ) || distance > perception->cone.view_distance ) { return std::nullopt; }

	// 足音が聞こえただけでは撃てない。地上から屋根の上を狙うときは、見つけた敵がそちらを向いている（update_chase_enemies）
	const bool is_same_height = std::abs( ppos.y() - transform->transform.get_position().y() ) < 2.f;
	if ( ppos.y() > 2.f && ! is_same_height ? ! perception->target_visible : ! ai::is_in_view_cone( eye, transform->transform.forward(), perception->cone, chest ) ) { return std::nullopt; }

	// 銃から見て、さえぎる物が無い所を狙う。まず胸、隠れていれば頭（低い物の陰で立っている）。頭は体の真上で調べ、覗いて横へ出した顔は狙わない。屋根の上の頭も狙わない
	std::vector< std::pair< Vector, float > > smokes;    // 視線を遮る煙の球（中心と半径）
	get_entity_manager()->for_each< blue_sky::ecs::SmokeComponent, TransformComponent >( [&] ( core::ecs::EntityId, const auto& s, const auto& t ) { smokes.emplace_back( t.transform.get_position(), s.radius ); } );
	const Vector forward = transform->transform.forward();
	const Vector gun = transform->transform.get_position() + Vector( forward.z(), 0.f, -forward.x() ) * 0.43f + Vector( 0.f, 1.14f, 0.f );    // 右の肩（銃を構える所）
	auto is_open = [&] ( const Vector& point )
	{
		// 目から見えて、銃からも届くこと。体を寄せた壁・薄い板も、さえぎる物として数える
		// 弾は銃口から point の少し上へ飛ぶ。入口の上の壁・屋根の縁をかすめて抜けないよう、その筋も調べる
		if ( ! is_open_to_player( eye, point ) || ! is_open_to_player( gun, point ) || ! is_open_to_player( gun, point + Vector( 0.f, 0.1f, 0.f ) ) ) { return false; }

		return std::none_of( smokes.begin(), smokes.end(), [&] ( const auto& s ) { return ai::segment_intersects_sphere( eye, point, s.first, s.second ); } );
	};

	if ( is_open( chest ) ) { return chest; }

	const Vector head = ppos + Vector( 0.f, get_eye_height(), 0.f );
	if ( ppos.y() < 2.f && is_open( head ) ) { return head; }

	return std::nullopt;
}

void EnemyAiTestScene::update_burst( std::size_t index )
{
	constexpr float slow_time = 3.f;    // 続けて当たると走れなくなり、歩くのも遅くなる（2.4m/s）。敵に追いつかれるので、近くの陰へ隠れる

	auto& c = chase_enemies_[ index ];
	auto& enemy = *enemies_[ index ];
	const float dt = get_time_manager()->get_delta_time();
	auto* transform = enemy.get_component< TransformComponent >();

	if ( enemy.get_component< blue_sky::ecs::PerceptionComponent >()->downed ) { c.burst_left = 0; c.aim_timer = 0.f; return; }

	c.is_aiming = true;
	const auto target = find_shot_target( enemy );
	if ( target ) { c.aim_point = chase_burst::track( c.aim_point, * target + Vector( 0.f, 0.1f, 0.f ), dt ); }    // 見えなくなったら、最後に狙った所へ撃ち続ける

	const Vector to_aim = c.aim_point - transform->transform.get_position();
	core::math::Quaternion facing;
	facing.set_yaw_pitch_roll( std::atan2( to_aim.x(), to_aim.z() ), 0.f, 0.f );
	transform->transform.set_rotation( facing );

	auto random = [&] ( float from, float to ) { return std::uniform_real_distribution< float >( from, to )( shot_random_ ); };

	for ( c.burst_timer -= dt; c.burst_timer <= 0.f && c.burst_left > 0; c.burst_timer += chase_burst::interval )
	{
		--c.burst_left;
		if ( ! target && ++c.burst_blind >= chase_burst::blind_rounds ) { c.burst_left = 0; }

		// 最後の 1 発だけ、路地に返るこだまが長く残る
		play_sound_3d( get_enemy_sound( c.burst_left == 0 ? "shot" : c.burst_left % 3 == 0 ? "rapid1" : c.burst_left % 3 == 1 ? "rapid2" : "rapid3", index ).c_str(), c.muzzle );
		attacker_ = index;
		c.recoil = 0.45f;
		c.bullet_timer = 0.06f;
		c.bullet_from = c.muzzle;

		const float distance = ( c.aim_point - c.muzzle ).length();
		const bool is_hit = target && ( c.aim_point - ( * target + Vector( 0.f, 0.1f, 0.f ) ) ).length() < chase_burst::hit_radius && random( 0.f, 1.f ) < chase_burst::get_hit_rate( distance );
		if ( is_hit )
		{
			++c.burst_hits;
			c.bullet_to = c.aim_point;
			c.is_wall_hit = false;
			player_hp_  = ( std::max )( 0.f, player_hp_ - chase_burst::damage );
			hit_flash_  = 0.35f;
			hurt_timer_ = 5.f;
			if ( c.burst_hits >= chase_burst::heavy_hits ) { slow_timer_ = slow_time; }
			play_sound( "shot-hit" );
		}
		else
		{
			// 少しずつ散って、体の横を抜け、後ろの壁や地面に当たる
			const float spread = 0.03f * distance;
			const Vector side = Vector( to_aim.z(), 0.f, - to_aim.x() ) * ( 1.f / ( std::max )( 0.001f, std::hypot( to_aim.x(), to_aim.z() ) ) );
			const Vector passed = ( c.aim_point + side * ( random( -1.f, 1.f ) * spread ) + Vector( 0.f, random( -0.5f, 1.f ) * spread, 0.f ) - c.bullet_from ) * 1.8f;
			const auto wall = get_physics_manager()->ray_test_closest( c.bullet_from, c.bullet_from + passed, & player_->get_component< RigidBodyComponent >()->handle );
			c.bullet_to = c.bullet_from + passed * ( wall.hit ? wall.fraction : 1.f );    // 弾の筋は、当たった壁で止める
			c.is_wall_hit = wall.hit;
			miss_flash_ = 0.25f;
			if ( c.burst_left % 3 == 0 ) { play_sound( "shot-miss" ); }
		}
		if ( player_hp_ <= 0.f ) { c.burst_left = 0; }
	}

	if ( c.burst_left == 0 )
	{
		c.aim_timer = c.lost_aim_time = 0.f;
		c.shot_hold_timer = c.burst_hits > 0 ? 1.4f : 0.6f;    // 撃ち終えた後の間。足が鈍っていても、近くの角の裏まで届く
		blue_sky::debug_log( string_t( c.is_sentry ? "[追いかけっこ] 見張りの連射　当たり " : "[追いかけっこ] 連射　当たり " ) + std::to_string( c.burst_hits ) + " 発・体力 " + std::to_string( static_cast< int >( player_hp_ ) ) + "・距離 " + std::to_string( static_cast< int >( ( c.aim_point - c.muzzle ).length() ) ) + "m" );
	}
}

void EnemyAiTestScene::update_chase_shooting()
{
	// 腕がゆっくり上がってこちらを向き（chase_arm_time）、「カチッ」と狙いが定まり、少し置いてから撃つ。
	// この間に物陰へ入れば当たらない。2 体が同時に構えないよう、もう 1 体は少し待つ。長さを変えたら、音（chase-gun-aim.ogg）も作り直して合わせる
	constexpr float aim_time  = 1.8f;
	constexpr float slow_rate = 0.8f;    // 続けて当たって足が鈍っている間の、歩く速さの割合（2.4m/s）

	const float dt = get_time_manager()->get_delta_time();
	combat_tracers_.clear();

	if ( hurt_timer_ > 0.f )      { hurt_timer_ -= dt; }

	if ( hit_flash_ > 0.f )  { hit_flash_ -= dt; }
	if ( miss_flash_ > 0.f ) { miss_flash_ -= dt; }
	if ( slow_timer_ > 0.f ) { slow_timer_ -= dt; }

	bool is_targeted = false;
	for ( std::size_t index = 0; index < chase_enemies_.size(); ++index )
	{
		auto& c = chase_enemies_[ index ];
		auto& enemy = *enemies_[ index ];
		c.is_aiming = false;
		if ( c.shot_hold_timer > 0.f ) { c.shot_hold_timer -= dt; }

		// 後から気づいた方は、先に構えた方が撃つころまで待つ（どちらが撃ってくるかが分かるように）
		const bool is_other_aiming = c.aim_timer <= 0.f && std::any_of( chase_enemies_.begin(), chase_enemies_.end(), [&] ( const ChaseEnemy& other ) { return & other != & c && ( ( other.aim_timer > 0.f && other.aim_timer < 1.5f ) || other.burst_left > 0 ); } );

		const auto shot_target = find_shot_target( enemy );
		if ( c.react_timer > 0.f ) { c.react_timer -= dt; }
		if ( c.no_aim_timer > 0.f ) { c.no_aim_timer -= dt; }

		// 気づいてすぐには構えない（「見つけた！」と言う間。この間に、陰へ走れる）
		const bool is_ready = c.react_timer <= 0.f && c.no_aim_timer <= 0.f && c.land_timer <= 0.f && ! enemy.get_component< blue_sky::ecs::PatrolComponent >()->is_airborne() && c.prev_state == static_cast< int >( ai::AlertState::Alarmed );

		// 撃つのを優先する : 弾が届く間は足を止めて撃ち、届かなくなったら追いかける。もう 1 体が構えている間は、待たずに近づく
		const bool can_keep_aim = c.aim_timer > 0.f && c.lost_aim_time < 0.5f && hide_phase_ == HidePhase::None && enemy.get_component< blue_sky::ecs::AlertComponent >()->state == ai::AlertState::Alarmed && ! enemy.get_component< blue_sky::ecs::PerceptionComponent >()->downed;
		c.is_shooting = c.burst_left > 0 || ( c.no_aim_timer <= 0.f && ! is_other_aiming && ( shot_target || ( can_keep_aim && c.shot_hold_timer <= 0.f ) ) );

		if ( c.burst_left > 0 ) { update_burst( index ); }
		else if ( c.shot_hold_timer <= 0.f && is_ready && ! is_other_aiming && ( shot_target || can_keep_aim ) )
		{
			auto* transform = enemy.get_component< TransformComponent >();
			const Vector eye = transform->transform.get_position() + Vector( 0.f, enemy.get_component< blue_sky::ecs::PerceptionComponent >()->eye_height, 0.f );
			if ( shot_target ) { c.aim_point = * shot_target + Vector( 0.f, 0.1f, 0.f ); }    // 見えなくなったら、最後に見た所を狙ったまま待つ

			// 体ごとこちらを向く
			const Vector to_aim = c.aim_point - eye;
			core::math::Quaternion facing;
			facing.set_yaw_pitch_roll( std::atan2( to_aim.x(), to_aim.z() ), 0.f, 0.f );
			transform->transform.set_rotation( facing );

			if ( c.aim_timer <= 0.f ) { play_sound_3d( get_enemy_sound( "aim", index ).c_str(), eye ); }
			c.aim_timer += dt;
			c.lost_aim_time = shot_target ? 0.f : c.lost_aim_time + dt;
			c.is_aiming = true;
			combat_tracers_.push_back( c.muzzle );

			// 陰に入られても、銃が上がりきっていれば、最後に見た所へ数発撃つ（撃たれていると、はっきり分かるように）
			const bool is_suppressing = ! shot_target && c.aim_timer >= chase_arm_time;

			// 銃口の先に壁・屋根があって撃てないままなら、構えるのをやめて、撃てる所まで動く
			if ( c.aim_timer >= aim_time + 0.4f ) { c.no_aim_timer = 1.5f; }
			if ( ( c.aim_timer >= aim_time || is_suppressing ) && is_open_to_player( c.muzzle, c.aim_point ) )
			{
				c.burst_left  = chase_burst::rounds;
				c.burst_hits  = c.burst_blind = 0;
				c.burst_timer = 0.f;
				if ( ! is_suppressing ) { c.aim_point = chase_burst::get_first_aim( c.muzzle, c.aim_point ); }
			}
		}
		else
		{
			if ( c.aim_timer > 0.f )
			{
				stop_enemy_sound( "aim", index );    // 狙いを外せた。腕の力が抜ける音で、隠れられたと分かる
				play_sound_3d( get_enemy_sound( "unaim", index ).c_str(), c.muzzle );
			}
			c.aim_timer = c.lost_aim_time = 0.f;
		}
		is_targeted = is_targeted || c.is_aiming;
	}
	if ( ! is_targeted && hurt_timer_ <= 0.f ) { player_hp_ = ( std::min )( player_hp_max_, player_hp_ + 5.f * dt ); }

	fps_player_->move_speed = chase_run::walk_speed * ( slow_timer_ > 0.f ? slow_rate : 1.f ) * ( is_on_plank_ ? 0.6f : 1.f ) * ( 1.f - ( 1.f - chase_lean::speed_rate ) * std::abs( lean_ ) ) * ( is_crouched_ ? chase_run::crouch_speed / chase_run::walk_speed : 1.f ) * ( is_looking_ ? 0.4f : 1.f );    // 板の上は、落ちないようにゆっくり。覗いている間・しゃがんでいる間・双眼鏡をのぞいている間も遅い

	if ( player_hp_ <= 0.f )
	{
		is_shot_down_ = true;
		respawn_player();
	}
}

bool EnemyAiTestScene::is_open_to_player( const Vector& from, const Vector& point ) const
{
	// プレイヤー自身の剛体だけを通り抜けて、point まで調べる。手前で止めると、体を寄せた壁の裏でも見つかり、撃たれてしまう
	return ! get_physics_manager()->ray_test_closest( from, point, & player_->get_component< RigidBodyComponent >()->handle ).hit;
}

bool EnemyAiTestScene::can_catch( const core::ecs::Entity& enemy ) const
{
	const auto* et = enemy.get_component< TransformComponent >();
	if ( ! et || hide_phase_ == HidePhase::Inside ) { return false; }    // 隠れている間は update_hiding が決める

	constexpr float catch_radius = 1.3f, catch_height = 1.5f;

	const Vector from = et->transform.get_position() + Vector( 0.f, 1.f, 0.f );
	const Vector to   = get_player_chest();
	const Vector d    = to - from;

	if ( std::hypot( d.x(), d.z() ) > catch_radius || std::abs( d.y() ) > catch_height ) { return false; }

	// 薄い壁の向こうからは捕まらない。低い壁なら、上から手が届く
	const Vector ppos = player_transform_->transform.get_position();
	return is_open_to_player( from, to ) || is_open_to_player( from + Vector( 0.f, 0.6f, 0.f ), ppos + Vector( 0.f, is_crouched_ ? 0.85f : 1.45f, 0.f ) );
}

void EnemyAiTestScene::set_gates_closed( bool closed )
{
	for ( std::size_t i = 0; i < gate_doors_.size(); ++i )
	{
		// ちょうど門をくぐっている所には下ろさない（挟まれて動けなくなるため）
		const Vector to_player = player_transform_->transform.get_position() - gate_door_positions_[ i ];
		const bool is_passing = std::abs( to_player.x() ) < 1.6f && std::abs( to_player.z() ) < 1.6f && ( std::abs( to_player.x() ) < 0.8f || std::abs( to_player.z() ) < 0.8f );

		gate_closed_[ i ] = closed && ! is_passing;
		const Vector bottom = gate_door_positions_[ i ] + Vector( 0.f, gate_closed_[ i ] ? 0.f : -1000.f, 0.f );
		auto* t = gate_doors_[ i ]->get_component< TransformComponent >();
		t->transform.set_position( bottom );

		// 剛体がまだ無ければ（シーンの始まり）、PhysicsSystem がこの位置で作る
		if ( auto* rb = gate_doors_[ i ]->get_component< RigidBodyComponent >(); rb->handle.is_valid() )
		{
			core::math::Transform body;
			body.set_identity();
			body.set_position( bottom + rb->offset );
			rb->handle.set_world_transform( body );
			rb->handle.set_motion_state_transform( body );
		}
	}
}

void EnemyAiTestScene::reset_chase()
{
	has_item_ = false;
	gate_timer_ = 0.f;
	set_gates_closed( false );
	set_traps_visible( true );
	is_alarm_raised_ = false;
	alarm_hold_timer_ = 0.f;
	alarm_cause_.clear();
	roof_noise_radius_ = 0.f;
	view_timer_ = 0.f;
	shutter_ = 0.f;
	throw_timer_ = 0.f;
	steal_timer_ = 0.f;
	thrown_->get_component< TransformComponent >()->transform.set_position( Vector( 0.f, -1000.f, 0.f ) );
	std::fill( gate_shift_.begin(), gate_shift_.end(), 0.f );
	if ( item_scale_.length() > 0.f ) { target_->get_component< TransformComponent >()->scale = item_scale_; }
	else                              { item_scale_ = target_->get_component< TransformComponent >()->scale; }
	player_camera_->eye_offset = Vector( 0.f, 1.5f, 0.f );
	attacker_ = 0;
	is_on_plank_ = false;
	floor_step_ = 0.f;
	hurt_timer_ = 0.f;
	hide_phase_ = HidePhase::None;
	player_->get_component< blue_sky::ecs::PerceivableComponent >()->is_hidden = false;
	slow_timer_ = 0.f;
	miss_flash_ = 0.f;
	is_shot_down_ = false;
	fps_player_->move_speed = chase_run::walk_speed;
	lean_ = 0.f;
	crouch_ = 0.f;
	set_crouched( false );
	wants_crouch_ = false;
	fps_player_->can_sprint = true;
	fps_player_->controls_sprint = true;
	fps_player_->is_sprinting = false;
	stamina_ = {};
	is_looking_ = false;
	binoculars_ = 0.f;
	player_camera_->fov = default_fov_;
	fps_player_->look_rate = 1.f;
	breath_timer_ = 0.f;
	fps_player_->roll = 0.f;
	player_prev_position_ = player_spawn_;

	if ( fps_player_ )
	{
		fps_player_->sprint_multiplier = chase_run::run_speed / chase_run::walk_speed;
		fps_player_->yaw = player_start_yaw_;
		fps_player_->pitch = player_start_pitch_;
	}

	// box-1x1x1 は底面原点。1 辺 0.5 なので、中心を合わせるには底を 0.25 下げる
	target_->get_component< TransformComponent >()->transform.set_position( item_position_ - Vector( 0.f, 0.25f, 0.f ) );

	for ( std::size_t i = 0; i < chase_enemies_.size(); ++i )
	{
		auto& c = chase_enemies_[ i ];
		c.prev_position = c.home;
		c.step_distance = 0.f;
		c.prev_state = 0;
		c.search_time = 0.f;
		c.look_timer = 0.f;
		c.searched.clear();
		c.down_timer = 0.f;
		c.empty_time = 0.f;
		c.was_chasing = c.has_arrived = c.is_reachable = false;
		c.approach_time = c.stuck_time = c.react_timer = c.fall_speed = c.land_timer = c.stall_time = c.no_aim_timer = 0.f;
		c.was_airborne = c.is_stall_logged = c.is_shooting = false;
		c.lost_aim_time = 0.f;
		c.climb_goal.reset();
		c.peek = SIZE_MAX;
		c.reach_position = Vector( 0.f, -100.f, 0.f );
		c.talk_timer = 0.4f + 0.3f * static_cast< float >( i );
		c.since_detected = 100.f;
		c.cause.clear();
		stop_enemy_sound( "chasing", i );
		c.post = 0;
		c.post_timer = 0.f;
		c.aim_timer = c.shot_hold_timer = c.arm = c.recoil = c.bullet_timer = 0.f;
		c.burst_left = 0;
		c.is_aiming = false;

		enemies_[ i ]->get_component< TransformComponent >()->transform.set_position( c.home );

		auto* perception = enemies_[ i ]->get_component< blue_sky::ecs::PerceptionComponent >();
		perception->downed = false;
		perception->has_last_seen = false;
		perception->target_visible = false;

		auto* patrol = enemies_[ i ]->get_component< blue_sky::ecs::PatrolComponent >();
		if ( ! c.is_sentry ) { patrol->waypoints = chase_patrol_; }
		patrol->current = 0;
		patrol->wait_timer = 0.f;
		patrol->jump_timer = -1.f;
		patrol->passed_via = SIZE_MAX;
		patrol->is_falling = patrol->is_led = false;
		patrol->path.clear();
		patrol->path_flags.clear();
		patrol->current_path_point = 0;
	}
}

void EnemyAiTestScene::set_traps_visible( bool visible )
{
	for ( std::size_t i = 0; i < trap_marks_.size(); ++i )
	{
		trap_marks_[ i ]->get_component< TransformComponent >()->transform.set_position( trap_mark_positions_[ i ] + Vector( 0.f, visible ? 0.f : -1000.f, 0.f ) );
	}
}

void EnemyAiTestScene::raise_alarm( const string_t& cause, const Vector& position )
{
	if ( is_alarm_raised_ ) { return; }

	// 警報は 1 回だけ。鳴った後は仕掛けが切れるので、北の門も通れるようになる
	is_alarm_raised_ = true;
	set_traps_visible( false );
	alarm_cause_ = cause;
	blue_sky::debug_log( "[追いかけっこ] 警報 : " + cause );

	gate_timer_ = 8.f;
	set_gates_closed( true );
	alarm_hold_timer_ = 0.6f;    // 敵は少し立ち止まる（逃げる向きを選ぶ間を作る）
	play_sound( "gate-close" );
	play_sound_3d( "alarm", position );

	for ( std::size_t i = 0; i < enemies_.size(); ++i )
	{
		auto* perception = enemies_[ i ]->get_component< blue_sky::ecs::PerceptionComponent >();
		auto* alert      = enemies_[ i ]->get_component< blue_sky::ecs::AlertComponent >();

		// 先に倒しておいた敵も警報で起きる
		perception->downed = false;
		carried_ = nullptr;

		chase_enemies_[ i ].known_position = position;
		chase_enemies_[ i ].since_detected = ( std::min )( chase_enemies_[ i ].since_detected, 0.6f );    // 場所は伝わったが、姿を見たわけではない
		perception->last_seen_position = position;
		perception->has_last_seen = true;
		alert->awareness = 1.f;
		alert->state = ai::AlertState::Alarmed;
	}
}

core::math::Vector EnemyAiTestScene::find_lookout( const Vector& target, const Vector& from ) const
{
	const Vector chest = target + Vector( 0.f, 1.f, 0.f );
	Vector best( target.x(), 0.f, target.z() );    // どこからも見えなければ真下へ
	float best_distance = 1000.f;

	for ( const auto& p : chase_lookouts_ )
	{
		const Vector eye = p + Vector( 0.f, 1.f, 0.f );
		const Vector to = chest - eye;
		const float distance = ( p - from ).length();

		if ( distance < best_distance && to.length() <= 18.f && ! get_physics_manager()->ray_test( eye, chest - to * ( 0.6f / to.length() ) ) )
		{
			best = p;
			best_distance = distance;
		}
	}

	return best;
}

void EnemyAiTestScene::update_chase_item()
{
	const float  dt   = get_time_manager()->get_delta_time();
	const Vector ppos = player_transform_->transform.get_position();

	if ( escaped_timer_ > 0.f )    { escaped_timer_ -= dt; }
	if ( alarm_hold_timer_ > 0.f ) { alarm_hold_timer_ -= dt; }

	target_spin_ += dt * 1.5f;
	core::math::Quaternion q;
	q.set_yaw_pitch_roll( target_spin_, 0.f, 0.f );
	target_->get_component< TransformComponent >()->transform.set_rotation( q );

	// 仕掛け : 触れると警報
	if ( ! is_alarm_raised_ )
	{
		for ( const auto& trap : chase_layout_traps_ )
		{
			if ( ppos.y() < trap.top && trap.rect.contains( ppos.x(), ppos.z() ) )
			{
				raise_alarm( trap.cause, ppos );
				break;
			}
		}
	}

	// 盗む : それだけでは鳴らない。静かに盗めたら、見つからないように歩いて出られる
	if ( ! has_item_ && chase_input_.interact && chase_focus_ == ChaseFocus::Item )
	{
		has_item_ = true;
		escaped_timer_ = 0.f;
		fps_player_->sprint_multiplier = chase_run::loaded_speed / chase_run::walk_speed;    // 品物が重いので、走るのが少し遅くなる
		steal_timer_ = 0.25f;

		play_sound( "pickup" );
		blue_sky::debug_log( is_alarm_raised_ ? "[追いかけっこ] 品物を盗んだ（警報の後）" : "[追いかけっこ] 品物を静かに盗んだ" );
	}

	if ( gate_timer_ > 0.f )
	{
		gate_timer_ -= dt;
		if ( gate_timer_ <= 0.f )
		{
			set_gates_closed( false );
			play_sound( "gate-open" );
		}
	}

	// 敵に聞こえる音。走ると速いが足音で居場所が分かる。歩けば静か（立ち止まっていれば、走るキーを押していても鳴らない）
	auto* pv = player_->get_component< blue_sky::ecs::PerceivableComponent >();
	const Vector moved = ppos - player_prev_position_;
	const bool is_moving  = std::hypot( moved.x(), moved.z() ) > 0.5f * dt;
	const bool is_running = pv->emitting_noise && is_moving;
	is_moving_ = is_moving;
	const bool is_high    = ppos.y() > 2.f;
	const bool is_grounded = fps_player_->is_grounded;

	// 跳んだ後は、上向きの速さが増えないようにする（角に当たって高い屋根へ跳ね上がるのを防ぐ）
	rise_limit_ = is_grounded ? 3.5f : ( std::max )( 0.f, rise_limit_ - 9.8f * dt );
	if ( auto* rb = player_->get_component< RigidBodyComponent >(); rb->handle.is_valid() && ! chase_uses_jet )
	{
		Vector v = get_physics_manager()->get_rigid_body_linear_velocity( rb->handle );
		if ( v.y() > rise_limit_ + 0.3f )
		{
			v.set_y( rise_limit_ + 0.3f );
			get_physics_manager()->set_rigid_body_linear_velocity( rb->handle, v );
		}
	}

	is_on_plank_ = false;
	for ( const auto& p : chase_planks_ ) { is_on_plank_ = is_on_plank_ || ( p.rect.contains( ppos.x(), ppos.z(), 0.1f ) && ppos.y() > p.low.y - 0.1f && ppos.y() < p.high.y + 0.3f ); }
	const bool is_on_plate = ppos.y() < 0.3f && is_grounded && std::any_of( noisy_floors_.begin(), noisy_floors_.end(), [&] ( const chase_stage::Rect& r ) { return r.contains( ppos.x(), ppos.z() ); } );

	pv->emitting_noise = ( is_running && ! is_high ) || ( is_on_plate && is_moving );
	pv->noise_loudness = is_running ? 1.f : is_crouched_ ? 0.3f : 0.75f;    // 走ると 10m、鉄板を歩くと 7.5m、しゃがんで歩くと 3m。区画が狭いので、ほかのステージ（15m）より短くする
	noise_cause_ = is_on_plate ? "鉄板を踏む音を聞かれた" : "走る足音を聞かれた";

	// 屋根の上の音は、敵の動き方が違う（真下ではなく、見える所へ回る）ので分けて扱う。品物を持つと、歩いても響く
	roof_noise_radius_ = ! is_high || ! is_moving || ! is_grounded ? 0.f : is_running ? 12.f : has_item_ ? 8.f : is_on_plank_ ? 5.f : 0.f;
	if ( is_crouched_ ) { roof_noise_radius_ *= 0.4f; }    // しゃがんで歩くと、足音が小さい

	// 自分の足音。走ると大きく、しゃがむと小さい（敵に届く広さと、耳に聞こえる大きさをそろえる）
	if ( is_grounded && is_moving && ! is_on_plate )
	{
		foot_distance_ += std::hypot( moved.x(), moved.z() );
		if ( foot_distance_ >= ( is_running ? 1.9f : is_crouched_ ? 1.0f : 1.35f ) )
		{
			foot_distance_ = 0.f;
			play_footstep( is_running ? 1.f : is_crouched_ ? 0.2f : is_high && has_item_ ? 0.75f : 0.45f );
		}
	}

	// 板はきしみ、鉄板は響く（進んだ距離で鳴らす）
	if ( ( is_on_plank_ || is_on_plate ) && is_grounded && is_moving )
	{
		if ( floor_step_ <= 0.f ) { play_sound( is_on_plank_ ? "creak" : "plate" ); floor_step_ = 0.7f; }
		floor_step_ -= std::hypot( moved.x(), moved.z() );
	}
	else if ( ! is_on_plank_ && ! is_on_plate )
	{
		floor_step_ = 0.f;
	}

	update_hiding();

	player_prev_position_ = ppos;

	// 逃げ切る : 品物を持って、どれかの門から外へ出る。すぐ最初から始められる
	if ( has_item_ && ( std::abs( ppos.x() ) > chase_stage::escape_half || std::abs( ppos.z() ) > chase_stage::escape_half ) )
	{
		play_sound( "clear" );
		is_quiet_escape_ = ! is_alarm_raised_;
		blue_sky::debug_log( string_t( "[追いかけっこ] 逃げ切った（" ) + ( ppos.z() > chase_stage::escape_half ? "北" : ppos.x() > 0.f ? "東" : "西" ) + "の門" + ( is_quiet_escape_ ? "・気づかれずに" : "" ) + "）" );
		begin_run_end( RunEnd::Escaped );
	}
}

void EnemyAiTestScene::read_chase_input()
{
	chase_input_ = {};
	auto* input = get_input();
	const int wheel = input->pop_mouse_wheel_queue();
	if ( input->is_blocked() ) { return; }

	chase_input_.wheel    = wheel;
	chase_input_.use      = input->is_key_pushed( VK_LBUTTON );
	chase_input_.use_held = input->is_key_down( VK_LBUTTON );
	chase_input_.interact = input->is_key_pushed( VK_RBUTTON );
	chase_input_.run      = input->is_key_down( VK_LSHIFT );
	chase_input_.forward  = input->press( core::input::Button::UP ) && ! input->press( core::input::Button::DOWN );
	chase_input_.crouch   = input->is_key_pushed( VK_LCONTROL ) || input->is_key_pushed( VK_CONTROL );
	chase_input_.lean     = ( input->is_key_down( 'E' ) ? 1 : 0 ) - ( input->is_key_down( 'Q' ) ? 1 : 0 );
	for ( int i = 0; i < static_cast< int >( ChaseItem::Max ); ++i )
	{
		if ( input->is_key_pushed( '1' + i ) ) { chase_input_.number = i; }
	}
}

void EnemyAiTestScene::apply_chase_input()
{
	constexpr int count = static_cast< int >( ChaseItem::Max );
	int index = static_cast< int >( chase_item_ );
	if ( chase_input_.wheel != 0 && ! is_looking_ )  { index = ( index + ( chase_input_.wheel > 0 ? count - 1 : 1 ) ) % count; }
	if ( chase_input_.number >= 0 ) { index = chase_input_.number; }

	if ( index != static_cast< int >( chase_item_ ) )
	{
		chase_item_ = static_cast< ChaseItem >( index );
		play_sound( "select" );
		item_switch_timer_ = 0.15f;
	}

	update_chase_focus();
}

void EnemyAiTestScene::update_throw()
{
	constexpr float throw_time = 0.35f;
	const float dt = get_time_manager()->get_delta_time();
	landed_item_ = ChaseItem::None;

	const bool can_throw = chase_item_ == ChaseItem::Firework || chase_item_ == ChaseItem::Smoke;
	if ( throw_timer_ <= 0.f && chase_input_.use && can_throw && hide_phase_ == HidePhase::None )
	{
		const Vector forward( std::sin( fps_player_->yaw ), 0.f, std::cos( fps_player_->yaw ) );
		const Vector right( forward.z(), 0.f, -forward.x() );
		const Vector eye = player_transform_->transform.get_position() + player_camera_->eye_offset - Vector( 0.f, 0.1f, 0.f );    // 覗いていれば、角の向こうへ投げられる

		// 壁の手前で止める（最も遠くて 8m）
		float reach = 8.f;
		while ( reach > 1.f && get_physics_manager()->ray_test( eye + forward * 0.5f, eye + forward * ( reach + 0.4f ) ) ) { reach -= 0.5f; }

		throw_item_ = chase_item_;
		throw_from_ = eye + right * ( 0.3f * ( 1.f - std::abs( lean_ ) ) ) + forward * 0.5f - Vector( 0.f, 0.3f, 0.f );
		throw_to_   = Vector( eye.x() + forward.x() * reach, 0.2f, eye.z() + forward.z() * reach );
		if ( throw_item_ == ChaseItem::Smoke )    // 煙は、落ちた面（屋根・段の上も）から上がる
		{
			throw_to_.set_y( find_floor( Vector( throw_to_.x(), eye.y(), throw_to_.z() ), 30.f ).value_or( 0.f ) + 0.2f );
		}
		throw_timer_ = throw_time;
		play_sound( "throw" );
	}

	if ( throw_timer_ <= 0.f ) { return; }

	throw_timer_ -= dt;
	auto* transform = thrown_->get_component< TransformComponent >();
	if ( throw_timer_ <= 0.f )
	{
		landed_item_ = throw_item_;
		transform->transform.set_position( Vector( 0.f, -1000.f, 0.f ) );
		return;
	}

	const float t = 1.f - throw_timer_ / throw_time;
	transform->transform.set_position( throw_from_ + ( throw_to_ - throw_from_ ) * t + Vector( 0.f, 4.f * t * ( 1.f - t ), 0.f ) );
}

void EnemyAiTestScene::begin_view_move( float time )
{
	view_from_ = player_transform_->transform.get_position() + player_camera_->eye_offset;
	view_from_yaw_   = fps_player_->yaw;
	view_from_pitch_ = fps_player_->pitch;
	view_timer_ = view_time_ = time;
}

void EnemyAiTestScene::set_crouched( bool is_crouched )
{
	if ( is_crouched == is_crouched_ ) { return; }
	is_crouched_ = is_crouched;
	if ( player_->get_component< RigidBodyComponent >()->handle.is_valid() ) { play_sound( "crouch" ); }

	// 体の当たりを低くする（1.6m → 0.9m）。剛体は、消しておくと次の PhysicsSystem の更新で今の位置に作り直される
	auto* rb = player_->get_component< RigidBodyComponent >();
	rb->shape_size = Vector( 0.3f, is_crouched ? 0.3f : 1.f, 0.f );
	rb->offset     = Vector( 0.f, is_crouched ? 0.45f : 0.8f, 0.f );
	if ( ! rb->handle.is_valid() ) { return; }

	get_physics_manager()->destroy_rigid_body( rb->handle );
	core::math::Quaternion upright;    // 視点の傾きのまま作ると、体が傾いてしまう。視点の向きは FpsPlayerControlSystem が入れ直す
	upright.set_yaw_pitch_roll( 0.f, 0.f, 0.f );
	player_transform_->transform.set_rotation( upright );
}

void EnemyAiTestScene::update_crouch()
{
	// 左 Ctrl を押すたびに、しゃがむ・立つが切り替わる。走ろうとしたときと、隠れ場所に入ったときは立つ。当たりの形を替えると落ちる速さが消えるので、替えるのは足が着いているときだけ
	const bool can_change = run_end_ == RunEnd::None && hide_phase_ == HidePhase::None && fps_player_->is_grounded;
	if ( chase_input_.crouch ) { wants_crouch_ = ! wants_crouch_; }
	if ( ( chase_input_.run && chase_input_.forward && ! stamina_.is_exhausted ) || run_end_ != RunEnd::None || hide_phase_ != HidePhase::None ) { wants_crouch_ = false; }
	if ( can_change && wants_crouch_ ) { set_crouched( true ); }
	else if ( can_change && is_crouched_ )
	{
		// 頭の上がつかえている間は、立てない
		const Vector ppos = player_transform_->transform.get_position();
		const auto* body = & player_->get_component< RigidBodyComponent >()->handle;
		bool is_open = true;
		for ( const Vector& shift : { Vector( 0.f, 0.f, 0.f ), Vector( 0.27f, 0.f, 0.f ), Vector( -0.27f, 0.f, 0.f ), Vector( 0.f, 0.f, 0.27f ), Vector( 0.f, 0.f, -0.27f ) } )
		{
			is_open = is_open && ! get_physics_manager()->ray_test_closest( ppos + shift + Vector( 0.f, 0.5f, 0.f ), ppos + shift + Vector( 0.f, 1.65f, 0.f ), body ).hit;
		}
		if ( is_open ) { set_crouched( false ); }
	}
	fps_player_->can_sprint = ! is_crouched_;
	player_->get_component< blue_sky::ecs::PerceivableComponent >()->is_traced_to_end = true;

	constexpr float crouch_time = 0.18f;
	const float dt = get_time_manager()->get_delta_time();
	crouch_ = std::clamp( crouch_ + ( is_crouched_ ? dt : - dt ) / crouch_time, 0.f, 1.f );

	// 地上では、敵に上半身も見える（低い物の陰は、しゃがまないと隠れられない）。屋根の上は、これまでどおり足元だけで決める
	const bool is_high = player_transform_->transform.get_position().y() > 2.f;

	// しゃがんでいると見つかりにくい : 見える距離が縮み、気づかれるまでも長くなる。もう見つかって追われている間は、効かない
	constexpr float gain = 1.25f;
	const bool is_chased = std::any_of( enemies_.begin(), enemies_.end(), [] ( const auto* e ) { return e->template get_component< blue_sky::ecs::AlertComponent >()->state == ai::AlertState::Alarmed; } );
	const float visibility = is_crouched_ && ! is_chased ? chase_run::crouch_visibility : 1.f;
	player_->get_component< blue_sky::ecs::PerceivableComponent >()->visibility = visibility;
	for ( auto* e : enemies_ ) { e->get_component< blue_sky::ecs::AlertComponent >()->gain_per_sec = gain * visibility; }

	player_->get_component< blue_sky::ecs::PerceivableComponent >()->body_offset = Vector( 0.f, is_high ? 0.f : is_crouched_ ? 0.65f : 1.3f, 0.f );
}

core::math::Vector EnemyAiTestScene::get_player_chest() const
{
	return player_transform_->transform.get_position() + Vector( 0.f, is_crouched_ ? 0.5f : 1.f, 0.f );
}

float EnemyAiTestScene::get_eye_height() const
{
	const float t = crouch_ * crouch_ * ( 3.f - 2.f * crouch_ );
	return 1.5f - 0.7f * t;
}

void EnemyAiTestScene::update_binoculars()
{
	// 双眼鏡を選んで左クリックすると目に当て、もう一度押すと下ろす。のぞいている間は、ホイールで倍率を変える
	constexpr float zooms[] = { 3.f, 6.f, 10.f };
	constexpr float raise_time = 0.22f;
	const float dt = get_time_manager()->get_delta_time();

	// 走る・跳ぶ・隠れる・撃たれる・道具を替えると、下ろす
	const bool can_look = chase_item_ == ChaseItem::Binoculars && run_end_ == RunEnd::None && hide_phase_ == HidePhase::None && fps_player_->is_grounded && ! stamina_.is_running && slow_timer_ <= 0.f;
	const bool was_looking = is_looking_;
	if ( ! can_look )            { is_looking_ = false; }
	else if ( chase_input_.use ) { is_looking_ = ! is_looking_; }
	if ( is_looking_ != was_looking )
	{
		play_sound( is_looking_ ? "binoculars-up" : "binoculars-down" );
		if ( is_looking_ ) { zoom_step_ = 0; zoom_ = zooms[ 0 ]; }
	}

	if ( is_looking_ && chase_input_.wheel != 0 )
	{
		const int step = std::clamp( zoom_step_ + ( chase_input_.wheel > 0 ? 1 : -1 ), 0, static_cast< int >( std::size( zooms ) ) - 1 );
		if ( step != zoom_step_ ) { zoom_step_ = step; play_sound( "binoculars-zoom" ); }
	}

	binoculars_ = std::clamp( binoculars_ + ( is_looking_ ? dt : -dt ) / raise_time, 0.f, 1.f );
	zoom_ += ( zooms[ zoom_step_ ] - zoom_ ) * ( 1.f - std::exp( - dt * 14.f ) );

	// 視野は、画面に大きく写る割合（tan）で決める。目に当てる途中は、その間をなめらかに通る
	const float magnify = std::pow( zoom_, binoculars_ * binoculars_ * ( 3.f - 2.f * binoculars_ ) );
	const float half = std::atan( std::tan( ::math::degree_to_radian( default_fov_ * 0.5f ) ) / magnify );
	player_camera_->fov = half * 2.f * 180.f / 3.14159265f;
	fps_player_->look_rate = 1.f / magnify;
}

void EnemyAiTestScene::update_run()
{
	// 左 Shift を押している間だけ走る。前へ進むときだけで、しゃがんでいる・覗いている・撃たれて足が鈍っている間は走れない
	const float dt = get_time_manager()->get_delta_time();
	const bool can_run = run_end_ == RunEnd::None && hide_phase_ == HidePhase::None && ! is_crouched_ && slow_timer_ <= 0.f && chase_input_.lean == 0 && std::abs( lean_ ) < 0.2f;
	stamina_.update( can_run && chase_input_.run && chase_input_.forward, is_moving_, dt );
	fps_player_->is_sprinting = stamina_.is_running;

	// 息の音 : 苦しいほど、速く大きい。走れるかどうかは、これで分かる
	if ( breath_timer_ > 0.f ) { breath_timer_ -= dt; }
	if ( run_end_ == RunEnd::None && breath_timer_ <= 0.f && ( stamina_.is_exhausted || stamina_.breath < chase_run::panting_breath ) )
	{
		const float tired = stamina_.is_exhausted ? 1.f : 1.f - stamina_.breath / chase_run::panting_breath;
		breath_count_ = ( breath_count_ + 1 ) % 2;
		play_sound_at_volume( stamina_.is_exhausted ? ( breath_count_ ? "breath-hard-1" : "breath-hard-2" ) : ( breath_count_ ? "breath-1" : "breath-2" ), 0.35f + 0.5f * tired );
		breath_timer_ = 0.85f - 0.15f * tired;
	}
}

void EnemyAiTestScene::update_lean()
{
	// Q・E を押している間だけ、顔を左右へ出す。走っている間・空中・隠れている間はできない
	const float dt = get_time_manager()->get_delta_time();
	const bool can_lean = run_end_ == RunEnd::None && hide_phase_ == HidePhase::None && fps_player_->is_grounded && ! stamina_.is_running;
	const float goal = can_lean ? static_cast< float >( chase_input_.lean ) : 0.f;

	// 顔が壁の中へ入らない所まで。前後と上下に少しずらした線でも確かめる（斜めの壁・角・低い軒）
	float limit = 1.f;
	const float direction = goal != 0.f ? goal : lean_;
	if ( direction != 0.f )
	{
		constexpr float length = chase_lean::side + chase_lean::wall_margin;
		const Vector forward( std::sin( fps_player_->yaw ), 0.f, std::cos( fps_player_->yaw ) );
		const Vector side = Vector( forward.z(), 0.f, -forward.x() ) * std::copysign( length, direction );
		const Vector eye = player_transform_->transform.get_position() + Vector( 0.f, get_eye_height(), 0.f );
		const auto* body = & player_->get_component< RigidBodyComponent >()->handle;

		for ( const Vector& shift : { Vector( 0.f, 0.f, 0.f ), forward * 0.16f, forward * -0.16f, Vector( 0.f, 0.12f, 0.f ), Vector( 0.f, -0.2f, 0.f ) } )
		{
			const auto hit = get_physics_manager()->ray_test_closest( eye + shift, eye + shift + side, body );
			if ( hit.hit ) { limit = ( std::min )( limit, chase_lean::limit_from_hit( hit.fraction, length ) ); }
		}
	}

	// 反対側へ替えるときは、まっすぐを通ってから（壁の調べは、いま傾いている側にも効かせる）
	lean_ = goal * lean_ < 0.f ? chase_lean::step( lean_, 0.f, 1.f, dt ) : chase_lean::step( lean_, goal, limit, dt );
	fps_player_->roll = - chase_lean::tilt * chase_lean::ease( lean_ );    // 右へ覗くと、右へ傾く

}

void EnemyAiTestScene::update_chase_view()
{
	const float dt = get_time_manager()->get_delta_time();
	const Vector ppos = player_transform_->transform.get_position();
	const bool is_inside = hide_phase_ == HidePhase::Entering || hide_phase_ == HidePhase::Inside;
	update_crouch();
	update_run();
	update_binoculars();
	update_lean();

	Vector eye = ppos + Vector( 0.f, run_end_ == RunEnd::Down ? 0.35f : get_eye_height(), 0.f );
	if ( is_inside )
	{
		const auto& h = chase_hideouts_[ hideout_ ];
		eye = Vector( ( h.rect.min_x + h.rect.max_x ) * 0.5f, h.eye_height, ( h.rect.min_z + h.rect.max_z ) * 0.5f );
	}
	else
	{
		eye += chase_lean::offset( lean_, fps_player_->yaw );
	}

	if ( view_timer_ > 0.f )
	{
		view_timer_ = ( std::max )( 0.f, view_timer_ - dt );
		const float x = 1.f - view_timer_ / view_time_;
		const float t = x * x * ( 3.f - 2.f * x );
		eye = view_from_ + ( eye - view_from_ ) * t;

		// 向き : 隠れるときは外、捕まったときは敵の方へ、近い回り方で向ける
		float goal = 0.f;
		bool turns = false;
		if ( hide_phase_ == HidePhase::Entering )
		{
			const auto& h = chase_hideouts_[ hideout_ ];
			goal = std::atan2( h.exit.x - ( h.rect.min_x + h.rect.max_x ) * 0.5f, h.exit.z - ( h.rect.min_z + h.rect.max_z ) * 0.5f );
			turns = true;
		}
		else if ( run_end_ == RunEnd::Caught || run_end_ == RunEnd::Down )
		{
			const Vector to = enemies_[ attacker_ ]->get_component< TransformComponent >()->transform.get_position() - ppos;
			goal = std::atan2( to.x(), to.z() );
			turns = true;
		}
		if ( turns )
		{
			fps_player_->yaw   = view_from_yaw_ + std::remainder( goal - view_from_yaw_, 6.2831853f ) * t;
			fps_player_->pitch = view_from_pitch_ * ( 1.f - t );
		}
	}

	if ( hide_phase_ == HidePhase::Inside && chase_hideouts_[ hideout_ ].has_lid ) { fps_player_->pitch = ( std::max )( 0.f, fps_player_->pitch ); }    // ふたがあるので、上は向けない

	player_camera_->eye_offset = eye - ppos;

	// 覆い : 視点が中へ入りかけてから閉じ、出るときはすぐ開く
	const bool closes = hide_phase_ == HidePhase::Inside || ( hide_phase_ == HidePhase::Entering && view_timer_ < view_time_ * 0.5f );
	shutter_ = std::clamp( shutter_ + ( closes ? dt : -dt ) / 0.2f, 0.f, 1.f );
}

void EnemyAiTestScene::begin_run_end( RunEnd kind )
{
	if ( run_end_ != RunEnd::None ) { return; }

	run_end_ = kind;
	run_end_timer_ = 1.2f;

	if ( hide_phase_ != HidePhase::None )
	{
		// 隠れ場所から引き出される
		const auto& h = chase_hideouts_[ hideout_ ];
		begin_view_move( 0.3f );
		hide_phase_ = HidePhase::None;
		const Vector ppos = player_transform_->transform.get_position();
		teleport_player( Vector( h.exit.x, h.exit.y, h.exit.z ) );
		player_camera_->eye_offset += ppos - player_transform_->transform.get_position();
	}
	else if ( kind != RunEnd::Escaped )
	{
		begin_view_move( 0.3f );
	}
	run_end_position_ = player_transform_->transform.get_position();

	for ( std::size_t i = 0; i < chase_enemies_.size(); ++i ) { stop_enemy_sound( "chasing", i ); stop_enemy_sound( "aim", i ); chase_enemies_[ i ].is_aiming = false; }
	for ( auto* e : enemies_ ) { e->get_component< blue_sky::ecs::PatrolComponent >()->move_speed = 0.f; }
	combat_tracers_.clear();
}

void EnemyAiTestScene::update_run_end()
{
	// 逃げ切ったときは、そのまま外へ歩いていける。ほかは、その場で止める
	if ( run_end_ != RunEnd::Escaped ) { teleport_player( run_end_position_ ); }

	run_end_timer_ -= get_time_manager()->get_delta_time();
	if ( run_end_timer_ > 0.f ) { return; }

	const bool is_escaped = run_end_ == RunEnd::Escaped;
	run_end_ = RunEnd::None;
	reset_run();
	fade_in_timer_ = 0.3f;
	escaped_timer_ = is_escaped ? 4.f : 0.f;
	caught_flash_  = is_escaped ? 0.f : 4.f;
}

void EnemyAiTestScene::draw_run_end() const
{
	const ImVec2 size = ImGui::GetIO().DisplaySize;
	auto fade = [&] ( float alpha ) { ImGui::GetForegroundDrawList()->AddRectFilled( ImVec2( 0.f, 0.f ), size, IM_COL32( 0, 0, 0, static_cast< int >( std::clamp( alpha, 0.f, 1.f ) * 255.f ) ) ); };

	if ( run_end_ == RunEnd::None )
	{
		if ( fade_in_timer_ > 0.f ) { fade( fade_in_timer_ / 0.3f ); }
		return;
	}

	auto text = [&] ( const string_t& s, float font_size, float top )
	{
		core::graphics::TextStyle style;
		style.text_color = Color::White;
		style.font_size = font_size;
		const float width = get_graphics_manager()->measure_text_width( s.c_str(), font_size );
		draw_over( [this, s, font_size, top, width, style] { get_graphics_manager()->draw_text( 960.f - width * 0.5f, top, 1910.f, top + font_size * 1.4f, s.c_str(), style ); } );
	};
	text( run_end_ == RunEnd::Escaped ? "逃げ切った！" : run_end_ == RunEnd::Caught ? "捕まった" : "倒れた", 84.f, 400.f );
	if ( run_end_ != RunEnd::Escaped ) { text( caught_text_, 36.f, 530.f ); }

	fade( 1.f - run_end_timer_ / 0.25f );
}

core::ecs::Entity* EnemyAiTestScene::spawn_surface_box( const Vector& center, const Vector& half, chase_stage::Paint paint, chase_stage::Skin skin, bool is_solid )
{
	using chase_stage::Paint;
	using chase_stage::Skin;

	/// 模様（横の面・上の面）、模様 1 枚の大きさ (m)、貼り方（0 : 世界の座標で続ける / 1 : 割り切れる数だけ並べる / 2 : 1 面に 1 枚）、足元の暗さ、掛ける色
	struct Surface { const char* side; const char* top; float tile, fit, grime; Color color; };

	auto surface = [&] () -> Surface
	{
		switch ( skin )
		{
		case Skin::Bin:       return { "bin",       "tin",       1.f, 2.f, 0.45f, Color::White };
		case Skin::Tin:       return { "tin",       "tin",       1.f, 1.f, 0.30f, Color::White };
		case Skin::Cardboard: return { "cardboard", "cardboard", 1.f, 2.f, 0.30f, Color( 1.05f, 1.f, 0.95f, 1.f ) };
		case Skin::Car:       return { "car",       "tin",       1.f, 2.f, 0.30f, Color::White };
		case Skin::Glass:     return { "glass",     "glass",     1.f, 2.f, 0.00f, Color::White };
		case Skin::Rubber:    return { "roof",      "roof",      1.f, 0.f, 0.00f, Color( 0.18f, 0.18f, 0.20f, 1.f ) };
		case Skin::Metal:     return { "concrete",  "concrete",  1.f, 0.f, 0.00f, Color( 0.45f, 0.58f, 0.95f, 1.f ) };
		case Skin::Lamp:      return { "concrete",  "concrete",  1.f, 0.f, 0.00f, Color( 1.3f, 1.2f, 0.85f, 1.f ) };
		default: break;
		}

		const bool is_facade = skin == Skin::Facade;
		const char* wall = is_facade ? "facade" : "brick";
		const float tile = is_facade ? 2.1f : 1.8f, fit = is_facade ? 1.f : 0.f;

		switch ( paint )
		{
		case Paint::OuterWall: return { "concrete", "concrete", 3.5f, 0.f, 0.50f, Color( 0.86f, 0.85f, 0.82f, 1.f ) };
		case Paint::Center:    return { "plaster",  "roof",     3.0f, 0.f, 0.45f, Color( 1.05f, 0.98f, 0.82f, 1.f ) };
		case Paint::NorthEast: return { wall,       "roof",     tile, fit, 0.45f, Color( 1.05f, 0.72f, 0.56f, 1.f ) };
		case Paint::SouthEast: return { wall,       "roof",     tile, fit, 0.45f, Color( 0.90f, 0.80f, 0.90f, 1.f ) };
		case Paint::SouthWest: return { wall,       "roof",     tile, fit, 0.45f, Color( 0.78f, 0.88f, 0.70f, 1.f ) };
		case Paint::NorthWest: return { wall,       "roof",     tile, fit, 0.45f, Color( 0.74f, 0.88f, 0.98f, 1.f ) };
		case Paint::Cover:     return { "crate",    "crate",    1.2f, 1.f, 0.35f, Color::White };
		case Paint::Tower:     return { "shutter",  "shutter",  2.5f, 0.f, 0.00f, Color( 1.15f, 0.22f, 0.16f, 1.f ) };
		case Paint::Gate:      return { "concrete", "tile",     2.0f, 0.f, 0.20f, Color( 0.28f, 0.95f, 0.48f, 1.f ) };
		case Paint::GateDoor:  return { "shutter",  "shutter",  2.0f, 0.f, 0.30f, Color( 1.00f, 0.22f, 0.50f, 1.f ) };
		case Paint::Doorway:   return { "crate",    "crate",    0.6f, 0.f, 0.20f, Color( 1.30f, 0.88f, 0.48f, 1.f ) };
		case Paint::Courtyard: return { "tile",     "tile",     2.4f, 0.f, 0.00f, Color( 0.70f, 1.00f, 1.02f, 1.f ) };
		case Paint::StairTread: return { "iron",     "steel",    0.6f, 0.f, 0.00f, Color( 1.10f, 1.08f, 1.05f, 1.f ) };
		case Paint::Iron:       return { "iron",     "iron",     0.9f, 0.f, 0.00f, Color::White };
		case Paint::Chimney:   return { "brick",    "roof",     1.8f, 0.f, 0.00f, Color( 0.85f, 0.45f, 0.36f, 1.f ) };
		default:               return { "concrete", "concrete", 2.0f, 0.f, 0.00f, Color::White };
		}
	}();

	auto* e = spawn_solid_box( center, half, surface.color, nullptr, is_solid );
	surface_color_ = surface.color;

	// 単色のシェーダーを、模様を貼るものに替える
	auto* graphics = get_graphics_manager();
	auto* shader = graphics->clone_shader( graphics->get_shader( "box_surface" ) );
	auto path = [] ( const char* name ) { return "media/texture/chase/" + string_t( name ) + ".jpg"; };
	shader->set_texture_at( 0, graphics->load_texture( path( surface.side ).c_str() ) );
	shader->set_texture_at( 1, graphics->load_texture( path( surface.top ).c_str() ) );
	shader->set_color( "color", surface.color );
	shader->set_float( "tile", surface.tile );
	shader->set_float( "fit", surface.fit );
	shader->set_float( "grime", surface.grime );

	if ( auto* unicolor = graphics->resolve_shader( cloned_shaders_.back() ) ) { graphics->destroy_shader( unicolor ); }
	graphics->resolve_model( cloned_models_.back() )->set_shader_at( 0, shader );
	cloned_shaders_.back() = graphics->get_shader_handle_of( shader );

	return e;
}

void EnemyAiTestScene::build_chase_body( std::size_t index )
{
	auto add = [&] ( const Vector& size, const Color& color )
	{
		auto* e = spawn_solid_box( Vector( 0.f, -1000.f, 0.f ), size * 0.5f, color, nullptr, false );
		chase_enemies_[ index ].parts.push_back( { e, size, cloned_shaders_.back() } );
		return e;
	};

	/// 絵を貼った部品
	auto add_painted = [&] ( const Vector& size, const char* side, const char* top )
	{
		auto* e = add( size, Color::White );
		chase_enemies_[ index ].parts.back().shader = set_box_texture( * e, side, top );
		return e;
	};

	auto* head = add_painted( Vector( 0.34f, 0.34f, 0.34f ), "robot-head", "robot-plain" );
	glow_parts_.push_back( { 1 + index, head, chase_enemies_[ index ].parts.back().shader, Color::White } );
	add( Vector( 0.28f, 0.08f, 0.06f ), Color( 1.f, 0.95f, 0.75f, 1.f ) );     // 目（どちらを見ているか）
	add_painted( Vector( 0.19f, 0.19f, 0.64f ), "robot-arm", "robot-plain" );  // 左腕
	add_painted( Vector( 0.20f, 0.20f, 0.68f ), "robot-arm", "robot-plain" );  // 右腕
	add_painted( Vector( 0.12f, 0.15f, 0.56f ), "robot-gun", "robot-gun" );    // 銃。腕と面が重なるとちらつくので、腕（太さ 0.20）より一回り細くして、中から出す
	add( Vector( 0.13f, 0.12f, 0.13f ), Color::White );                        // 頭の上の灯（後ろからでも状態が分かる）
	add( Vector( 0.16f, 0.10f, 0.05f ), Color::White );                        // 胸の灯
}

void EnemyAiTestScene::update_chase_body( std::size_t index )
{
	const float dt = get_time_manager()->get_delta_time();
	auto& c = chase_enemies_[ index ];
	const auto* body = enemies_[ index ]->get_component< TransformComponent >();
	const Vector feet    = body->transform.get_position();
	const Vector forward = body->transform.forward();
	const Vector right( forward.z(), 0.f, -forward.x() );
	const float  yaw  = std::atan2( forward.x(), forward.z() );
	const float  rise = body->scale.y() / chase_body_size.y();    // 倒れると、体と一緒に沈む

	// 腕 : 狙う間、時間をかけて上がる。狙いを外すと下がる
	const float t = std::clamp( c.aim_timer / chase_arm_time, 0.f, 1.f );
	c.arm = c.is_aiming ? ( std::max )( c.arm - dt * 2.f, t * t * ( 3.f - 2.f * t ) ) : ( std::max )( 0.f, c.arm - dt * ( c.recoil > 0.f ? 0.3f : 1.8f ) );
	c.recoil = ( std::max )( 0.f, c.recoil - dt * 3.f );
	if ( c.bullet_timer > 0.f ) { c.bullet_timer -= dt; }

	/// 箱を、中心・向き（pitch は下向きが正）で置く。box-1x1x1 は底面が原点なので、その分ずらす
	auto place = [&] ( std::size_t part_index, const Vector& center, float part_yaw, float pitch )
	{
		auto& part = c.parts[ part_index ];
		auto* transform = part.entity->get_component< TransformComponent >();
		core::math::Quaternion q;
		q.set_yaw_pitch_roll( part_yaw, pitch, 0.f );
		const Vector up( std::sin( pitch ) * std::sin( part_yaw ), std::cos( pitch ), std::sin( pitch ) * std::cos( part_yaw ) );
		transform->transform.set_rotation( q );
		transform->transform.set_position( center - up * ( part.size.y() * 0.5f ) );
	};
	auto direction = [] ( float a, float pitch ) { return Vector( std::sin( a ) * std::cos( pitch ), - std::sin( pitch ), std::cos( a ) * std::cos( pitch ) ); };

	// 首 : 状態ごとに見方が変わる。気づいた方へは、体より先に首が向く
	const auto* perception = enemies_[ index ]->get_component< blue_sky::ecs::PerceptionComponent >();
	const auto  state = enemies_[ index ]->get_component< blue_sky::ecs::AlertComponent >()->state;
	const bool  is_down = perception->downed;
	c.body_clock += dt;
	const Vector to_known = ( state == ai::AlertState::Alarmed && perception->target_visible ? player_transform_->transform.get_position() : perception->last_seen_position ) - feet;
	const float  known_yaw = std::clamp( std::remainder( std::atan2( to_known.x(), to_known.z() ) - yaw, 6.28318531f ), -1.3f, 1.3f );
	float head_goal = 0.3f * std::sin( c.body_clock * 0.9f ), head_speed = 1.5f, ready_goal = 0.f, lean_goal = 0.f;
	switch ( state )
	{
	case ai::AlertState::Suspicious: head_goal = known_yaw; head_speed = 5.f; break;
	case ai::AlertState::Searching:  head_goal = 0.95f * std::sin( c.body_clock * 3.2f ); head_speed = 6.f; ready_goal = 0.30f; lean_goal = 0.05f; break;
	case ai::AlertState::Alarmed:    head_goal = known_yaw; head_speed = 9.f; ready_goal = 0.22f; lean_goal = 0.13f; break;
	default: break;
	}
	if ( is_down ) { head_goal = 0.5f; ready_goal = 0.f; lean_goal = 0.22f; }
	c.head_yaw += std::clamp( head_goal - c.head_yaw, -head_speed * dt, head_speed * dt );
	c.ready    += std::clamp( ready_goal - c.ready, -1.5f * dt, 1.5f * dt );
	c.lean     += std::clamp( lean_goal - c.lean, -0.6f * dt, 0.6f * dt );

	const float  head_yaw = yaw + c.head_yaw, head_pitch = is_down ? 0.6f : c.lean * 1.2f;
	const Vector look = direction( head_yaw, head_pitch ), look_right( std::cos( head_yaw ), 0.f, - std::sin( head_yaw ) );
	const Vector head = feet + Vector( 0.f, 1.46f * rise, 0.f ) + forward * c.lean;
	place( 0, head, head_yaw, head_pitch );

	// 灯 : 色と光り方で状態を示す。探している間は、目の光が左右に走る
	float power = 0.55f;
	switch ( state )
	{
	case ai::AlertState::Suspicious: power = 0.65f + 0.35f * std::sin( c.body_clock * 5.f ); break;
	case ai::AlertState::Searching:  power = 1.f; break;
	case ai::AlertState::Alarmed:    power = 1.2f; break;
	default: break;
	}
	const float beacon = state == ai::AlertState::Alarmed ? ( std::fmod( c.body_clock * 5.f, 1.f ) < 0.55f ? 1.5f : 0.25f ) : state == ai::AlertState::Searching ? 0.8f + 0.4f * std::sin( c.body_clock * 6.4f ) : power;
	c.lamp_power[ 0 ] = is_down ? 0.f : power;
	c.lamp_power[ 1 ] = is_down ? 0.f : beacon;
	c.lamp_power[ 2 ] = is_down ? 0.f : power;
	const float eye_shift = state == ai::AlertState::Searching ? 0.09f * std::sin( c.body_clock * 9.f ) : 0.f;
	c.parts[ 1 ].entity->get_component< TransformComponent >()->scale = Vector( state == ai::AlertState::Searching ? 0.12f : state == ai::AlertState::Alarmed ? 0.32f : 0.26f, state == ai::AlertState::Alarmed ? 0.11f : 0.07f, 0.06f );
	c.lamp_position[ 0 ] = head + look * 0.18f + look_right * eye_shift + Vector( 0.f, 0.03f, 0.f );
	c.lamp_position[ 1 ] = head + Vector( 0.f, 0.23f, 0.f );
	c.lamp_position[ 2 ] = feet + forward * 0.21f + Vector( 0.f, 1.05f * rise, 0.f );
	place( 1, c.lamp_position[ 0 ], head_yaw, head_pitch );
	place( 5, c.lamp_position[ 1 ], head_yaw, 0.f );
	place( 6, c.lamp_position[ 2 ], yaw, 0.f );

	const core::Vector lamp = lamp_color( state );
	constexpr std::size_t lamp_parts[] = { 1, 5, 6 };
	for ( std::size_t i = 0; i < 3; ++i )
	{
		const float p = 0.12f + 1.6f * c.lamp_power[ i ], white = 0.25f * c.lamp_power[ i ];
		if ( auto* shader = get_graphics_manager()->resolve_shader( c.parts[ lamp_parts[ i ] ].shader ) ) { shader->set_color( "color", Color( lamp.x() * p + white, lamp.y() * p + white, lamp.z() * p + white, 1.f ) ); }
	}

	// 左腕 : 歩くと振る。探す・追う間は、少し前に構える
	constexpr float hanging = 1.45f;    // 腕を下げた角度
	const float swing = 0.45f * std::sin( c.walked * 2.2f ) * c.walk_speed;
	const Vector left_shoulder = feet - right * 0.42f + forward * ( c.lean * 0.6f ) + Vector( 0.f, 1.12f * rise, 0.f );
	const float left_pitch = hanging + swing - c.ready * 1.2f;
	place( 2, left_shoulder + direction( yaw, left_pitch ) * 0.27f, yaw, left_pitch );

	const Vector shoulder = feet + right * 0.43f + forward * ( c.lean * 0.6f ) + Vector( 0.f, 1.14f * rise, 0.f );
	const Vector to = ( c.is_aiming ? c.aim_point : player_transform_->transform.get_position() + Vector( 0.f, 1.1f, 0.f ) ) - shoulder;
	const float  aim_yaw   = std::atan2( to.x(), to.z() );
	const float  aim_pitch = - std::atan2( to.y(), std::hypot( to.x(), to.z() ) );
	const float  turn      = std::remainder( aim_yaw - yaw, 6.28318531f );
	const float  raised    = ( std::max )( c.arm, c.ready );    // 狙う前から、警戒していると少し持ち上げている
	const float  arm_yaw   = yaw + ( std::abs( turn ) < 1.2f ? turn : 0.f ) * c.arm;
	const float  arm_pitch = hanging - swing * ( 1.f - raised ) + ( aim_pitch - hanging ) * raised - 0.5f * c.recoil * c.recoil;
	const Vector along = direction( arm_yaw, arm_pitch );
	place( 3, shoulder + along * 0.29f, arm_yaw, arm_pitch );
	place( 4, shoulder + along * 0.80f, arm_yaw, arm_pitch );
	c.muzzle = shoulder + along * 1.08f;
}

void EnemyAiTestScene::draw_chase_lamps( std::size_t index ) const
{
	// 灯のまわりの光のにじみ。目から見えている灯だけに付ける（壁の向こうの敵は分からない）
	const auto& c = chase_enemies_[ index ];
	const auto&  frame = get_graphics_manager()->get_frame_render_data()->data();
	const ImVec2 size  = ImGui::GetIO().DisplaySize;
	const float  unit  = size.y / 1080.f;
	const Vector eye   = player_transform_->transform.get_position() + player_camera_->eye_offset;
	const Vector forward = enemies_[ index ]->get_component< TransformComponent >()->transform.forward();
	const core::Vector color = lamp_color( enemies_[ index ]->get_component< blue_sky::ecs::AlertComponent >()->state );
	auto* draw = ImGui::GetBackgroundDrawList();
	auto* smoke_entity = smoke_effect_ ? get_entity_manager()->find( *smoke_effect_ ) : nullptr;
	const auto* smoke  = smoke_entity ? smoke_entity->get_component< blue_sky::ecs::ParticleEffectComponent >() : nullptr;

	for ( std::size_t i = 0; i < 3; ++i )
	{
		const Vector to_eye = eye - c.lamp_position[ i ];
		const float  distance = to_eye.length();
		if ( c.lamp_power[ i ] <= 0.f || distance < 0.3f ) { continue; }

		// 目と胸の灯は、前からだけ見える
		const float yaw = std::atan2( forward.x(), forward.z() ) + ( i == 0 ? c.head_yaw : 0.f );
		const float facing = i == 1 ? 1.f : std::clamp( ( std::sin( yaw ) * to_eye.x() + std::cos( yaw ) * to_eye.z() ) / distance * 2.f, 0.f, 1.f );
		if ( facing <= 0.f || get_physics_manager()->ray_test( c.lamp_position[ i ], eye - to_eye * ( 0.5f / distance ) ) ) { continue; }

		const Vector clip = ( Vector( c.lamp_position[ i ].x(), c.lamp_position[ i ].y(), c.lamp_position[ i ].z(), 1.f ) * frame.view ) * frame.projection;
		if ( clip.w() < 0.25f ) { continue; }
		const float clearness = smoke ? chase_smoke::get_clearness( eye, c.lamp_position[ i ], smoke_entity->get_component< TransformComponent >()->transform.get_position(), smoke->age ) : 1.f;    // 煙越しの光は弱まる
		if ( clearness < 0.05f ) { continue; }

		const ImVec2 at( ( clip.x() / clip.w() * 0.5f + 0.5f ) * size.x, ( 0.5f - clip.y() / clip.w() * 0.5f ) * size.y );
		const float radius = std::clamp( ( i == 1 ? 250.f : 170.f ) / clip.w(), 14.f, 95.f ) * unit * ( 0.6f + 0.4f * c.lamp_power[ i ] );
		constexpr int layers = 14;    // 薄い円を重ねて、中心ほど明るく、縁の線が見えないようにする
		for ( int k = 0; k < layers; ++k )
		{
			const float r = 1.f - static_cast< float >( k ) / layers;
			draw->AddCircleFilled( at, radius * r, IM_COL32( static_cast< int >( color.x() * 255.f ), static_cast< int >( color.y() * 255.f ), static_cast< int >( color.z() * 255.f ), static_cast< int >( ( std::min )( 1.f, c.lamp_power[ i ] ) * facing * clearness * ( 2.f + 9.f * ( 1.f - r ) ) + 0.5f ) ), 40 );
		}
	}
}

void EnemyAiTestScene::draw_chase_bullet( std::size_t index ) const
{
	const auto& c = chase_enemies_[ index ];
	if ( c.bullet_timer <= 0.f && ( ! c.is_aiming || c.burst_left > 0 ) ) { return; }

	const auto&  frame = get_graphics_manager()->get_frame_render_data()->data();
	const ImVec2 size  = ImGui::GetIO().DisplaySize;
	auto clip = [&] ( const Vector& p ) { return ( Vector( p.x(), p.y(), p.z(), 1.f ) * frame.view ) * frame.projection; };

	const float unit = size.y / 1080.f;
	auto* draw = ImGui::GetForegroundDrawList();

	// 画面に重ねて描くので、屋根や壁の向こうの光と弾の筋は、自分で隠す
	const Vector camera = player_transform_->transform.get_position() + player_camera_->eye_offset;
	auto is_shown = [&] ( const Vector& p )
	{
		const auto wall = get_physics_manager()->ray_test_closest( camera, p, & player_->get_component< RigidBodyComponent >()->handle );
		return ! wall.hit || ( wall.point - p ).length() < 0.15f;
	};
	const bool is_muzzle_shown = is_shown( c.bullet_timer > 0.f ? c.bullet_from : c.muzzle );
	if ( c.bullet_timer <= 0.f && ! is_muzzle_shown ) { return; }

	// 狙っている間 : 銃の照準の光。腕が上がるにつれて強くなり、向ききると鋭く光る（この後すぐ撃たれる）
	if ( c.is_aiming && c.bullet_timer <= 0.f )
	{
		const Vector eye = clip( c.muzzle );
		if ( eye.w() < 0.25f ) { return; }
		const ImVec2 at( ( eye.x() / eye.w() * 0.5f + 0.5f ) * size.x, ( 0.5f - eye.y() / eye.w() * 0.5f ) * size.y );
		const bool  is_locked = c.aim_timer >= chase_arm_time;
		const float power = c.arm * c.arm;
		const float radius = ( is_locked ? 34.f : 16.f ) * unit * power;
		for ( const float r : { 1.f, 0.6f, 0.32f } ) { draw->AddCircleFilled( at, radius * r, IM_COL32( 255, 50, 30, static_cast< int >( 70 * power ) ) ); }
		draw->AddCircleFilled( at, 3.5f * unit * power, IM_COL32( 255, 235, 225, 255 ) );
		if ( is_locked )
		{
			draw->AddLine( ImVec2( at.x - radius * 2.6f, at.y ), ImVec2( at.x + radius * 2.6f, at.y ), IM_COL32( 255, 120, 90, 200 ), 2.f * unit );
			draw->AddLine( ImVec2( at.x, at.y - radius * 1.3f ), ImVec2( at.x, at.y + radius * 1.3f ), IM_COL32( 255, 120, 90, 160 ), 2.f * unit );
		}
		return;
	}

	// 弾の筋。目の後ろへ抜ける所と、陰になっている所は描かない
	constexpr float near_w = 0.25f;
	const float fade = ( std::min )( 1.f, c.bullet_timer / 0.06f );
	auto to_screen = [&] ( const Vector& p ) { return ImVec2( ( p.x() / p.w() * 0.5f + 0.5f ) * size.x, ( 0.5f - p.y() / p.w() * 0.5f ) * size.y ); };
	auto cut = [&] ( const Vector& in, const Vector& out ) { const float t = ( near_w - in.w() ) / ( out.w() - in.w() ); return Vector( in.x() + ( out.x() - in.x() ) * t, in.y() + ( out.y() - in.y() ) * t, 0.f, near_w ); };
	constexpr int pieces = 12;
	for ( int i = 0; i < pieces; ++i )
	{
		const Vector path = c.bullet_to - c.bullet_from, from = c.bullet_from + path * ( static_cast< float >( i ) / pieces ), to = c.bullet_from + path * ( static_cast< float >( i + 1 ) / pieces );
		Vector a = clip( from ), b = clip( to );
		if ( ( a.w() < near_w && b.w() < near_w ) || ! is_shown( ( from + to ) * 0.5f ) ) { continue; }
		if ( a.w() < near_w ) { a = cut( b, a ); }
		if ( b.w() < near_w ) { b = cut( a, b ); }
		draw->AddLine( to_screen( a ), to_screen( b ), IM_COL32( 255, 190, 90, static_cast< int >( 70 * fade ) ), 14.f * unit );
		draw->AddLine( to_screen( a ), to_screen( b ), IM_COL32( 255, 244, 210, static_cast< int >( 235 * fade ) ), 3.f * unit );
	}

	// 壁や地面に当たった火花
	if ( const Vector spark = clip( c.bullet_to ); c.is_wall_hit && spark.w() > near_w && is_shown( c.bullet_to ) )
	{
		const ImVec2 at = to_screen( spark );
		const float radius = ( std::min )( 160.f / spark.w(), 90.f ) * unit;
		for ( int i = 0; i < 6; ++i )
		{
			const float a = 1.047f * i + 0.7f * c.burst_left, length = radius * ( i % 2 ? 1.f : 0.6f );
			draw->AddLine( at, ImVec2( at.x + std::cos( a ) * length, at.y + std::sin( a ) * length ), IM_COL32( 255, 210, 120, static_cast< int >( 230 * fade ) ), 2.5f * unit );
		}
		draw->AddCircleFilled( at, radius * 0.25f, IM_COL32( 255, 245, 210, static_cast< int >( 240 * fade ) ) );
	}
	if ( ! is_muzzle_shown ) { return; }

	// 銃口の火 : 長さの違う光の筋を放射状に。近いほど大きい
	const Vector muzzle = clip( c.bullet_from );
	if ( muzzle.w() < near_w ) { return; }
	const ImVec2 at = to_screen( muzzle );
	const float  radius = ( std::min )( 420.f / muzzle.w(), 260.f ) * unit * ( 0.6f + 0.4f * fade );
	for ( const float r : { 1.f, 0.6f, 0.3f } ) { draw->AddCircleFilled( at, radius * 0.8f * r, IM_COL32( 255, 170, 60, static_cast< int >( 60 * fade ) ) ); }
	for ( int i = 0; i < 9; ++i )
	{
		const float a = 0.35f + i * 0.698f + 0.4f * c.burst_left, length = radius * ( i % 3 == 0 ? 1.4f : i % 3 == 1 ? 0.8f : 1.05f ), width = radius * 0.13f;
		draw->AddTriangleFilled( ImVec2( at.x - std::sin( a ) * width, at.y + std::cos( a ) * width ), ImVec2( at.x + std::sin( a ) * width, at.y - std::cos( a ) * width ),
			ImVec2( at.x + std::cos( a ) * length, at.y + std::sin( a ) * length ), IM_COL32( 255, 215, 120, static_cast< int >( 230 * fade ) ) );
	}
	draw->AddCircleFilled( at, radius * 0.28f, IM_COL32( 255, 250, 230, static_cast< int >( 255 * fade ) ) );
}

void EnemyAiTestScene::update_chase_visuals()
{
	const float dt = get_time_manager()->get_delta_time();
	update_focus_glow();
	if ( fade_in_timer_ > 0.f )     { fade_in_timer_ -= dt; }
	if ( item_switch_timer_ > 0.f ) { item_switch_timer_ -= dt; }

	// 扉 : 上から下りてきて、開くときは上がる（当たりは、決まった瞬間に付く・消える）
	for ( std::size_t i = 0; i < gate_doors_.size(); ++i )
	{
		float& shift = gate_shift_[ i ];
		shift = std::clamp( shift + ( gate_closed_[ i ] ? dt / 0.35f : - dt / 0.6f ), 0.f, 1.f );
		const float up = shift > 0.f ? ( 1.f - shift * shift ) * chase_stage::outer_height : -1000.f;
		gate_doors_[ i ]->get_component< TransformComponent >()->transform.set_position( gate_door_positions_[ i ] + Vector( 0.f, up, 0.f ) );
	}

	// 盗んだ品物 : 手元へ飛んでくる
	if ( steal_timer_ > 0.f )
	{
		constexpr float steal_time = 0.25f;
		steal_timer_ -= dt;
		const float t = 1.f - ( std::max )( 0.f, steal_timer_ ) / steal_time;
		const Vector hand = player_transform_->transform.get_position() + player_camera_->eye_offset - Vector( 0.f, 0.45f, 0.f );
		auto* transform = target_->get_component< TransformComponent >();
		transform->transform.set_position( steal_timer_ > 0.f ? item_position_ + ( hand - item_position_ ) * ( t * t ) : Vector( 0.f, -1000.f, 0.f ) );
		transform->scale = item_scale_ * ( 1.f - 0.7f * t );
	}

	// 倒れた敵 : 崩れるように沈む。起きるときは戻る
	for ( auto* e : enemies_ )
	{
		const bool is_down = e->get_component< blue_sky::ecs::PerceptionComponent >()->downed;
		const Vector goal = is_down ? Vector( 1.0f, 0.4f, 0.8f ) : chase_body_size;
		auto& scale = e->get_component< TransformComponent >()->scale;
		scale = scale + ( goal - scale ) * ( std::min )( 1.f, dt * 12.f );
	}

	for ( std::size_t i = 0; i < chase_enemies_.size(); ++i ) { update_chase_body( i ); }
}

void EnemyAiTestScene::update_chase_focus()
{
	chase_focus_ = ChaseFocus::None;
	if ( run_end_ != RunEnd::None ) { return; }
	if ( hide_phase_ == HidePhase::Inside ) { chase_focus_ = ChaseFocus::Leave; return; }
	if ( hide_phase_ != HidePhase::None )   { return; }
	if ( carried_ )                         { chase_focus_ = ChaseFocus::Drop; return; }

	const Vector ppos = player_transform_->transform.get_position();
	const Vector eye  = ppos + player_camera_->eye_offset;
	const Vector look( std::sin( fps_player_->yaw ) * std::cos( fps_player_->pitch ), -std::sin( fps_player_->pitch ), std::cos( fps_player_->yaw ) * std::cos( fps_player_->pitch ) );

	// 手の届く物のうち、視線に一番近い物
	float best = 0.6f;
	auto consider = [&] ( ChaseFocus focus, const Vector& target )
	{
		const Vector to = target - eye;
		const float length = to.length();
		const float along = length < 0.3f ? 1.f : look.dot( to ) / length;
		if ( along <= best ) { return false; }

		best = along;
		chase_focus_ = focus;
		return true;
	};

	if ( ! has_item_ && ( item_position_ - eye ).length() < 2.2f ) { consider( ChaseFocus::Item, item_position_ ); }

	for ( std::size_t i = 0; i < chase_hideouts_.size() && ppos.y() < 1.f; ++i )
	{
		const auto& h = chase_hideouts_[ i ];
		const float dx = ppos.x() - std::clamp( ppos.x(), h.rect.min_x, h.rect.max_x );
		const float dz = ppos.z() - std::clamp( ppos.z(), h.rect.min_z, h.rect.max_z );
		if ( std::hypot( dx, dz ) > 1.4f ) { continue; }

		// 大きい物はどこを見ていてもよいように、目に一番近い所と真ん中の間を狙いとする
		const Vector target( ( h.rect.min_x + h.rect.max_x ) * 0.25f + ( ppos.x() - dx ) * 0.5f, 0.9f, ( h.rect.min_z + h.rect.max_z ) * 0.25f + ( ppos.z() - dz ) * 0.5f );
		if ( consider( ChaseFocus::Hideout, target ) ) { focus_hideout_ = i; }
	}

	// 敵 : 倒れていれば運ぶ（屋根の見張りは運べない）。背後からなら倒す（条件は try_neutralize と同じ）
	for ( std::size_t i = 0; i < enemies_.size(); ++i )
	{
		const auto* transform = enemies_[ i ]->get_component< TransformComponent >();
		const Vector epos = transform->transform.get_position();
		Vector to_player = ppos - epos;
		to_player.set_y( 0.f );
		const float distance = to_player.length();
		if ( std::abs( ppos.y() - epos.y() ) > 1.5f ) { continue; }

		if ( enemies_[ i ]->get_component< blue_sky::ecs::PerceptionComponent >()->downed )
		{
			if ( ! chase_enemies_[ i ].is_sentry && distance < 2.f && consider( ChaseFocus::DownedEnemy, epos + Vector( 0.f, 0.8f, 0.f ) ) ) { focus_enemy_ = i; }
		}
		else if ( distance > 0.01f && distance <= 2.5f && transform->transform.forward().dot( to_player ) / distance <= -0.2f )
		{
			if ( consider( ChaseFocus::EnemyBack, epos + Vector( 0.f, 1.2f, 0.f ) ) ) { focus_enemy_ = i; }
		}
	}
}

std::size_t EnemyAiTestScene::get_focused_object() const
{
	switch ( chase_focus_ )
	{
	case ChaseFocus::Item:        return 0;
	case ChaseFocus::EnemyBack:
	case ChaseFocus::DownedEnemy: return 1 + focus_enemy_;
	case ChaseFocus::Hideout:     return get_hideout_object( focus_hideout_ );
	default:                      return glow_.size();
	}
}

core::Color EnemyAiTestScene::get_glow_color( const Color& base, float glow ) const
{
	// 元の色と模様を残したまま、温かい光が当たったように明るくする（1 を超えてよい）
	const float t = glow * ( 0.30f + 0.06f * std::sin( glow_clock_ * 3.f ) );
	return Color( base.r() * ( 1.f + t ) + t * 0.5f, base.g() * ( 1.f + t ) + t * 0.44f, base.b() * ( 1.f + t ) + t * 0.32f, 1.f );
}

void EnemyAiTestScene::update_focus_glow()
{
	const float dt = get_time_manager()->get_delta_time();
	const std::size_t focused = get_focused_object();
	glow_clock_ += dt;

	for ( std::size_t i = 0; i < glow_.size(); ++i )
	{
		glow_[ i ] = std::clamp( glow_[ i ] + ( i == focused ? dt / 0.15f : - dt / 0.25f ), 0.f, 1.f );
	}

	// 敵の色は警戒の状態で変わるので、update_chase_enemies が決める
	for ( const auto& part : glow_parts_ )
	{
		if ( part.object >= 1 && part.object <= chase_enemies_.size() ) { continue; }
		if ( auto* shader = get_graphics_manager()->resolve_shader( part.shader ) ) { shader->set_color( "color", get_glow_color( part.color, glow_[ part.object ] ) ); }
	}
}

void EnemyAiTestScene::draw_focus_glow() const
{
	const auto&  frame = get_graphics_manager()->get_frame_render_data()->data();
	const ImVec2 size  = ImGui::GetIO().DisplaySize;
	const float  unit  = size.y / 1080.f;

	auto cross = [] ( const ImVec2& o, const ImVec2& a, const ImVec2& b ) { return ( a.x - o.x ) * ( b.y - o.y ) - ( a.y - o.y ) * ( b.x - o.x ); };

	for ( std::size_t object = 0; object < glow_.size(); ++object )
	{
		if ( glow_[ object ] <= 0.f ) { continue; }

		// 部品ごとに、画面での外形（凸の多角形）を作る
		std::vector< std::vector< ImVec2 > > hulls;
		for ( const auto& part : glow_parts_ )
		{
			if ( part.object != object ) { continue; }

			const auto* transform = part.entity->get_component< TransformComponent >();
			const Vector position = transform->transform.get_position();
			const Vector forward  = transform->transform.forward();
			const Vector right( forward.z(), 0.f, -forward.x() );
			const Vector scale = transform->scale;

			std::vector< ImVec2 > points;
			for ( int i = 0; i < 8; ++i )
			{
				const Vector corner = position + right * ( ( i & 1 ? 0.5f : -0.5f ) * scale.x() ) + forward * ( ( i & 2 ? 0.5f : -0.5f ) * scale.z() ) + Vector( 0.f, i & 4 ? scale.y() : 0.f, 0.f );
				const Vector clip = ( Vector( corner.x(), corner.y(), corner.z(), 1.f ) * frame.view ) * frame.projection;
				if ( clip.w() < 0.05f ) { break; }    // 目の後ろへ回り込む物は、輪郭を出さない（表面の明るさだけ）
				points.push_back( ImVec2( ( clip.x() / clip.w() * 0.5f + 0.5f ) * size.x, ( 0.5f - clip.y() / clip.w() * 0.5f ) * size.y ) );
			}
			if ( points.size() < 8 ) { continue; }

			std::sort( points.begin(), points.end(), [] ( const ImVec2& a, const ImVec2& b ) { return a.x < b.x || ( a.x == b.x && a.y < b.y ); } );
			std::vector< ImVec2 > hull;
			for ( int pass = 0; pass < 2; ++pass )
			{
				const std::size_t base = hull.size();
				for ( const auto& point : points )
				{
					while ( hull.size() >= base + 2 && cross( hull[ hull.size() - 2 ], hull.back(), point ) <= 0.f ) { hull.pop_back(); }
					hull.push_back( point );
				}
				hull.pop_back();
				std::reverse( points.begin(), points.end() );
			}
			hulls.push_back( hull );
		}

		auto is_inside_other = [&] ( const ImVec2& point, std::size_t own )
		{
			for ( std::size_t h = 0; h < hulls.size(); ++h )
			{
				if ( h == own ) { continue; }
				bool is_inside = true;
				for ( std::size_t i = 0; i < hulls[ h ].size() && is_inside; ++i ) { is_inside = cross( hulls[ h ][ i ], hulls[ h ][ ( i + 1 ) % hulls[ h ].size() ], point ) > 0.f; }
				if ( is_inside ) { return true; }
			}
			return false;
		};

		// 細い芯から外へ、薄く広くにじませる。部品どうしが重なる内側の線は出さない
		struct Stroke { float width, alpha; };
		constexpr Stroke strokes[] = { { 26.f, 0.05f }, { 16.f, 0.08f }, { 8.f, 0.16f }, { 2.5f, 0.75f } };
		const float strength = glow_[ object ] * ( 0.88f + 0.12f * std::sin( glow_clock_ * 3.f ) );
		auto* draw = ImGui::GetForegroundDrawList();

		for ( std::size_t h = 0; h < hulls.size(); ++h )
		{
			std::vector< std::vector< ImVec2 > > runs( 1 );
			for ( std::size_t i = 0; i < hulls[ h ].size(); ++i )
			{
				constexpr int steps = 16;
				const ImVec2 a = hulls[ h ][ i ], b = hulls[ h ][ ( i + 1 ) % hulls[ h ].size() ];
				for ( int n = 0; n < steps; ++n )
				{
					auto at = [&] ( float t ) { return ImVec2( a.x + ( b.x - a.x ) * t, a.y + ( b.y - a.y ) * t ); };
					if ( is_inside_other( at( ( n + 0.5f ) / steps ), h ) ) { if ( ! runs.back().empty() ) { runs.emplace_back(); } continue; }
					if ( runs.back().empty() ) { runs.back().push_back( at( static_cast< float >( n ) / steps ) ); }
					runs.back().push_back( at( ( n + 1.f ) / steps ) );
				}
			}

			for ( const auto& run : runs )
			{
				if ( run.size() < 2 ) { continue; }
				for ( const auto& s : strokes ) { draw->AddPolyline( run.data(), static_cast< int >( run.size() ), IM_COL32( 255, 232, 184, static_cast< int >( 255.f * s.alpha * strength ) ), 0, s.width * unit ); }
			}
		}
	}
}

void EnemyAiTestScene::draw_chase_item_panel() const
{
	const float unit = ImGui::GetIO().DisplaySize.y / 1080.f;
	const float right = ImGui::GetIO().DisplaySize.x;
	auto* draw = ImGui::GetForegroundDrawList();

	// 道具の絵。center を中心に、半分の大きさ r で描く
	auto icon = [&] ( ChaseItem item, const ImVec2& c, float r, int alpha )
	{
		auto at = [&] ( float x, float y ) { return ImVec2( c.x + x * r, c.y + y * r ); };
		switch ( item )
		{
		case ChaseItem::Firework:
			for ( int i = 0; i < 12; ++i )
			{
				const float a = i * 0.5236f, l = i % 2 ? 0.65f : 0.95f;
				draw->AddLine( at( std::cos( a ) * 0.25f, std::sin( a ) * 0.25f ), at( std::cos( a ) * l, std::sin( a ) * l ), i % 2 ? IM_COL32( 255, 220, 80, alpha ) : IM_COL32( 255, 110, 60, alpha ), r * 0.11f );
			}
			draw->AddCircleFilled( c, r * 0.18f, IM_COL32( 255, 255, 220, alpha ) );
			break;
		case ChaseItem::Smoke:
			draw->AddCircleFilled( at( -0.4f, 0.2f ),  r * 0.42f, IM_COL32( 150, 155, 165, alpha ) );
			draw->AddCircleFilled( at( 0.42f, 0.22f ), r * 0.40f, IM_COL32( 165, 170, 180, alpha ) );
			draw->AddCircleFilled( at( 0.02f, -0.2f ), r * 0.52f, IM_COL32( 205, 210, 220, alpha ) );
			break;
		case ChaseItem::Umbrella:
			draw->PathArcTo( at( 0.f, 0.05f ), r * 0.85f, 3.1416f, 6.2832f, 24 );
			draw->PathFillConvex( IM_COL32( 210, 50, 50, alpha ) );
			draw->AddLine( at( 0.f, -0.9f ), at( 0.f, 0.75f ), IM_COL32( 235, 225, 200, alpha ), r * 0.08f );
			draw->AddLine( at( 0.f, 0.75f ), at( 0.22f, 0.75f ), IM_COL32( 235, 225, 200, alpha ), r * 0.08f );
			break;
		case ChaseItem::Binoculars:
			for ( const float side : { -1.f, 1.f } )
			{
				const ImVec2 tube[] = { at( side * 0.22f - 0.17f, -0.65f ), at( side * 0.22f + 0.17f, -0.65f ), at( side * 0.46f + 0.36f, 0.35f ), at( side * 0.46f - 0.36f, 0.35f ) };
				draw->AddConvexPolyFilled( tube, 4, IM_COL32( 70, 78, 92, alpha ) );
				draw->AddCircleFilled( at( side * 0.46f, 0.42f ), r * 0.40f, IM_COL32( 45, 50, 60, alpha ) );
				draw->AddCircleFilled( at( side * 0.46f, 0.42f ), r * 0.28f, IM_COL32( 120, 190, 235, alpha ) );
			}
			draw->AddRectFilled( at( -0.14f, -0.35f ), at( 0.14f, 0.f ), IM_COL32( 95, 104, 120, alpha ) );
			break;
		default:
			draw->AddCircle( c, r * 0.5f, IM_COL32( 200, 200, 200, alpha ), 32, r * 0.08f );
			draw->AddLine( at( -0.35f, 0.35f ), at( 0.35f, -0.35f ), IM_COL32( 200, 200, 200, alpha ), r * 0.08f );
			break;
		}
	};

	// 選んでいる道具（大きい枠）と、その上に並ぶ全部の枠（番号の順）
	const ImVec2 box_min( right - 190.f * unit, 800.f * unit ), box_max( right - 30.f * unit, 960.f * unit );
	draw->AddRectFilled( box_min, box_max, IM_COL32( 0, 0, 0, 130 ), 10.f * unit );
	draw->AddRect( box_min, box_max, IM_COL32( 255, 255, 255, 230 ), 10.f * unit, 0, 3.f * unit );
	icon( chase_item_, ImVec2( right - 110.f * unit, 880.f * unit ), ( 58.f - 200.f * ( std::max )( 0.f, item_switch_timer_ ) ) * unit, 255 );

	for ( int i = 0; i < static_cast< int >( ChaseItem::Max ); ++i )
	{
		const bool is_selected = i == static_cast< int >( chase_item_ );
		const ImVec2 c( right + ( 40.f - 50.f * static_cast< float >( ChaseItem::Max ) + i * 50.f - 25.f ) * unit, 765.f * unit );
		const float half = 22.f * unit;
		draw->AddRectFilled( ImVec2( c.x - half, c.y - half ), ImVec2( c.x + half, c.y + half ), IM_COL32( 0, 0, 0, 130 ), 5.f * unit );
		if ( is_selected ) { draw->AddRect( ImVec2( c.x - half, c.y - half ), ImVec2( c.x + half, c.y + half ), IM_COL32( 255, 255, 255, 255 ), 5.f * unit, 0, 2.f * unit ); }
		icon( static_cast< ChaseItem >( i ), c, 16.f * unit, is_selected ? 255 : 130 );
	}

	string_t name = "何も持たない";
	if ( chase_item_ == ChaseItem::Firework ) { name = "花火（音でそらす）"; }
	if ( chase_item_ == ChaseItem::Smoke )    { name = "煙玉（姿を隠す）"; }
	if ( chase_item_ == ChaseItem::Binoculars ) { name = is_looking_ ? "双眼鏡 " + std::to_string( static_cast< int >( std::lround( zoom_ ) ) ) + " 倍（ホイールで変える）" : "双眼鏡（遠くを見る）"; }
	if ( chase_item_ == ChaseItem::Umbrella ) { name = "傘（落ちる間、押し続ける） 残り " + std::to_string( umbrella_count_ ); }

	core::graphics::TextStyle style;
	style.text_color = Color::White;
	style.font_size = 26.f;
	const float width = get_graphics_manager()->measure_text_width( name.c_str(), style.font_size );
	draw_over( [this, width, name, style] { get_graphics_manager()->draw_text( 1890.f - width, 972.f, 1910.f, 1010.f, name.c_str(), style ); } );
}

std::size_t EnemyAiTestScene::find_hideout_in_reach() const
{
	const Vector ppos = player_transform_->transform.get_position();
	std::size_t i = 0;
	for ( ; i < chase_hideouts_.size(); ++i )
	{
		const auto& h = chase_hideouts_[ i ];
		if ( ppos.y() < 1.f && ( h.rect.contains( ppos.x(), ppos.z() ) || std::hypot( ppos.x() - h.exit.x, ppos.z() - h.exit.z ) < ( h.is_soft ? 1.5f : 1.1f ) ) ) { break; }
	}
	return i;
}

void EnemyAiTestScene::begin_hiding( std::size_t index )
{
	hideout_ = index;
	hide_phase_ = HidePhase::Entering;
	hide_timer_ = 0.45f;
	begin_view_move( hide_timer_ );
	is_hide_seen_ = false;
	for ( std::size_t i = 0; i < chase_enemies_.size(); ++i )
	{
		is_hide_seen_ = is_hide_seen_ || ( chase_enemies_[ i ].since_detected < 0.4f && enemies_[ i ]->get_component< blue_sky::ecs::AlertComponent >()->state != ai::AlertState::Unaware );
	}
	play_sound( chase_hideouts_[ index ].is_soft ? "hide-boxes" : "hide-locker" );
}

bool EnemyAiTestScene::toggle_hiding()
{
	if ( hide_phase_ == HidePhase::Inside )
	{
		hide_phase_ = HidePhase::Leaving;
		hide_timer_ = 0.3f;
		begin_view_move( hide_timer_ );
		play_sound( chase_hideouts_[ hideout_ ].is_soft ? "hide-boxes" : "hide-locker" );
		return true;
	}
	if ( hide_phase_ != HidePhase::None ) { return true; }

	const std::size_t i = find_hideout_in_reach();
	if ( i == chase_hideouts_.size() ) { return false; }

	begin_hiding( i );
	return true;
}

void EnemyAiTestScene::update_hiding()
{
	auto* perceivable = player_->get_component< blue_sky::ecs::PerceivableComponent >();
	perceivable->is_hidden = false;
	if ( hide_phase_ == HidePhase::None ) { return; }

	const auto& h = chase_hideouts_[ hideout_ ];
	const Vector inside( h.inside.x, h.inside.y, h.inside.z );
	const Vector exit( h.exit.x, h.exit.y, h.exit.z );
	perceivable->emitting_noise = false;

	if ( hide_phase_ == HidePhase::Entering )
	{
		// 段ボールのほかは、入り終わるまで外に立っている
		teleport_player( h.is_soft ? inside : exit );
		for ( std::size_t i = 0; i < chase_enemies_.size(); ++i )
		{
			is_hide_seen_ = is_hide_seen_ || ( chase_enemies_[ i ].since_detected < 0.1f && enemies_[ i ]->get_component< blue_sky::ecs::AlertComponent >()->state != ai::AlertState::Unaware );
		}
		hide_timer_ -= get_time_manager()->get_delta_time();
		if ( hide_timer_ > 0.f ) { return; }

		hide_phase_ = HidePhase::Inside;
		fps_player_->yaw = std::atan2( exit.x() - ( h.rect.min_x + h.rect.max_x ) * 0.5f, exit.z() - ( h.rect.min_z + h.rect.max_z ) * 0.5f );    // 外を向く
		blue_sky::debug_log( string_t( "[追いかけっこ] " ) + h.name + "に隠れた" + ( is_hide_seen_ ? "（見られていた）" : "" ) );
	}

	if ( hide_phase_ == HidePhase::Leaving )
	{
		hide_timer_ -= get_time_manager()->get_delta_time();
		teleport_player( exit );
		if ( hide_timer_ <= 0.f ) { hide_phase_ = HidePhase::None; }
		return;
	}

	teleport_player( inside );
	perceivable->is_hidden = true;
	if ( ! is_hide_seen_ ) { return; }

	// 入る所を見られていた : 路地の敵がまっすぐ来て、引き出す（屋根の見張りは、知らせるだけで下りない）
	for ( std::size_t i = 0; i < enemies_.size(); ++i )
	{
		auto* perception = enemies_[ i ]->get_component< blue_sky::ecs::PerceptionComponent >();
		if ( chase_enemies_[ i ].is_sentry || perception->downed ) { continue; }

		perception->last_seen_position = exit;
		perception->has_last_seen = true;
		enemies_[ i ]->get_component< blue_sky::ecs::AlertComponent >()->awareness = 1.f;

		const Vector to_enemy = enemies_[ i ]->get_component< TransformComponent >()->transform.get_position() - exit;
		if ( std::hypot( to_enemy.x(), to_enemy.z() ) < 1.2f )
		{
			attacker_ = i;
			alarm_cause_ = "隠れる所を見られていた";
			respawn_player();
			return;
		}
	}
}

void EnemyAiTestScene::draw_hiding_view() const
{
	if ( shutter_ <= 0.f ) { return; }

	// 細いすき間だけ外が見える。覆いは、画面の端から端まで、上下から閉じる（文字と道具の欄は、この上に描く）
	const ImVec2 size = ImGui::GetIO().DisplaySize;
	const bool is_soft = chase_hideouts_[ hideout_ ].is_soft;
	const ImU32 color = is_soft ? IM_COL32( 70, 55, 25, 255 ) : IM_COL32( 10, 14, 30, 255 );
	auto* draw = ImGui::GetForegroundDrawList();
	auto fill = [&] ( float from, float to ) { draw->AddRectFilled( ImVec2( 0.f, size.y * from ), ImVec2( size.x, size.y * to ), color ); };

	if ( chase_hideouts_[ hideout_ ].has_lid )
	{
		// 少し持ち上げたふたと、入れ物の縁の間から見る（下を向くほど、すき間は画面の上へ動く）
		const auto& frame = get_graphics_manager()->get_frame_render_data()->data();
		const Vector forward( std::sin( fps_player_->yaw ), 0.f, std::cos( fps_player_->yaw ) );
		const Vector eye = player_transform_->transform.get_position() + player_camera_->eye_offset;
		auto to_screen = [&] ( float height )
		{
			const Vector p = eye + forward * 10.f + Vector( 0.f, height, 0.f );
			const Vector clip = ( Vector( p.x(), p.y(), p.z(), 1.f ) * frame.view ) * frame.projection;
			return clip.w() > 0.01f ? std::clamp( 0.5f - clip.y() / clip.w() * 0.5f, 0.f, 1.f ) : 0.f;
		};
		fill( 0.f, to_screen( 0.f ) * shutter_ );
		fill( 1.f - ( 1.f - to_screen( -3.f ) ) * shutter_, 1.f );    // 入れ物の縁。すぐ前の地面は見えない
		return;
	}

	fill( 0.f, 0.45f * shutter_ );
	const float slit = is_soft ? 0.47f : 0.49f;
	fill( 1.f - ( 1.f - slit ) * shutter_, 1.f );
}

void EnemyAiTestScene::draw_over( std::function< void() > draw ) const
{
	// draw_text は imgui より先に描かれるので、そのままでは覆いの下に隠れる。imgui の描く順の中へ差し込む
	draws_over_.push_back( std::move( draw ) );
	auto* list = ImGui::GetForegroundDrawList();
	list->AddCallback( [] ( const ImDrawList*, const ImDrawCmd* command ) { ( * static_cast< std::function< void() >* >( command->UserCallbackData ) )(); }, & draws_over_.back() );
	list->AddCallback( ImDrawCallback_ResetRenderState, nullptr );
}

std::optional< float > EnemyAiTestScene::find_floor( const Vector& from, float depth ) const
{
	const auto floor = get_physics_manager()->ray_test_closest( from, from - Vector( 0.f, depth, 0.f ), & player_->get_component< RigidBodyComponent >()->handle );
	return floor.hit ? std::optional< float >( floor.point.y() ) : std::nullopt;
}

void EnemyAiTestScene::update_enemy_footing( std::size_t index )
{
	auto& c = chase_enemies_[ index ];
	auto* patrol    = enemies_[ index ]->get_component< blue_sky::ecs::PatrolComponent >();
	auto* transform = enemies_[ index ]->get_component< TransformComponent >();
	const float dt  = get_time_manager()->get_delta_time();
	Vector pos = transform->transform.get_position();
	if ( c.land_timer > 0.f ) { c.land_timer -= dt; }

	// 歩く面は粗く、床より 20cm ほど高い所もあるので、本当の床（階段の段・板の上も）へ足を付ける。足の下に床が無ければ落ちる
	if ( patrol->jump_timer < 0.f )
	{
		constexpr float reach = 0.6f;
		c.fall_speed = patrol->is_falling ? c.fall_speed + 14.f * dt : 0.f;
		const float drop = c.fall_speed * dt;
		const float depth = reach + ( patrol->is_falling ? drop : 0.75f );    // 屋根のふちの段（約 60cm）は、落ちずに一段下りる
		auto floor = find_floor( pos + Vector( 0.f, reach, 0.f ), depth );

		// 真下が細いすき間（階段と屋根の間 など）でも、足の幅のどこかが乗っていれば落ちない
		for ( const Vector& foot : { Vector( 0.18f, 0.f, 0.f ), Vector( -0.18f, 0.f, 0.f ), Vector( 0.f, 0.f, 0.18f ), Vector( 0.f, 0.f, -0.18f ) } )
		{
			if ( floor ) { break; }
			floor = find_floor( pos + foot + Vector( 0.f, reach, 0.f ), depth );
		}
		if ( floor )
		{
			pos.set_y( * floor );
			if ( patrol->is_falling )
			{
				patrol->path.clear();
				if ( c.fall_speed < 4.7f ) { c.was_airborne = false; }    // 80cm より低い段なら、着地で固まらない（ふちで落ちては戻るのを繰り返し、動けなくなっていた）
			}
			patrol->is_falling = false;
		}
		else if ( pos.y() > 0.01f )
		{
			pos.set_y( ( std::max )( 0.f, pos.y() - drop ) );
			patrol->is_falling = true;
		}
		transform->transform.set_position( pos );
	}

	// 着地 : 重い音がして、少しの間動けない
	if ( c.was_airborne && ! patrol->is_airborne() )
	{
		c.land_timer = 0.45f;
		play_sound_3d( get_enemy_sound( "step1", index ).c_str(), pos );
		play_sound_3d( get_enemy_sound( "step2", index ).c_str(), pos );
	}
	c.was_airborne = patrol->is_airborne();
}

std::optional< core::math::Vector > EnemyAiTestScene::find_climb_goal( std::size_t index, const Vector& target ) const
{
	const Vector pos = enemies_[ index ]->get_component< TransformComponent >()->transform.get_position();

	// 階段と板は、歩ける面の外にある（端から端へ渡るだけ）。その途中にいる相手には、通り抜けて向こうの端まで行けば会える
	for ( const auto& crossing : enemy_crossings_ )
	{
		if ( crossing.is_jump ) { continue; }
		const Vector middle = crossing.via.value_or( crossing.b );
		const float low = ( std::min )( crossing.a.y(), crossing.b.y() ), high = ( std::max )( crossing.a.y(), crossing.b.y() );
		if ( target.y() < low + 0.25f || target.y() > high - 0.25f ) { continue; }

		const Vector along( middle.x() - crossing.a.x(), 0.f, middle.z() - crossing.a.z() ), to( target.x() - crossing.a.x(), 0.f, target.z() - crossing.a.z() );
		const float t = std::clamp( ( to.x() * along.x() + to.z() * along.z() ) / ( along.x() * along.x() + along.z() * along.z() ), 0.f, 1.f );
		if ( ( to - along * t ).length() > 0.8f && ! crossing.via ) { continue; }
		const Vector last( crossing.b.x() - middle.x(), 0.f, crossing.b.z() - middle.z() );
		if ( ( to - along * t ).length() > 0.8f && crossing.via )
		{
			const Vector rest( target.x() - middle.x(), 0.f, target.z() - middle.z() );
			const float k = std::clamp( ( rest.x() * last.x() + rest.z() * last.z() ) / ( last.x() * last.x() + last.z() * last.z() ), 0.f, 1.f );
			if ( ( rest - last * k ).length() > 0.8f ) { continue; }
		}

		auto get_length = [&] ( const Vector& goal )
		{
			std::vector< Vector > path;
			if ( ! navmesh_->find_path( pos, goal, path ) ) { return 0.f; }
			float length = 0.f;
			Vector from = pos;
			for ( const auto& p : path ) { length += ( p - from ).length(); from = p; }
			return length;
		};
		return get_length( crossing.a ) > get_length( crossing.b ) ? crossing.a : crossing.b;    // 遠い方の端が、向こう側
	}
	return std::nullopt;
}

void EnemyAiTestScene::lead_enemy( std::size_t index )
{
	auto& c = chase_enemies_[ index ];
	auto* patrol    = enemies_[ index ]->get_component< blue_sky::ecs::PatrolComponent >();
	auto* transform = enemies_[ index ]->get_component< TransformComponent >();
	const float dt  = get_time_manager()->get_delta_time();
	const Vector pos = transform->transform.get_position();
	Vector to = c.known_position - pos;
	const float height = std::abs( to.y() );
	to.set_y( 0.f );

	const bool is_path_ended = patrol->is_led || patrol->current_path_point >= patrol->path.size();
	const bool is_wanted = c.since_detected < 0.3f && ! c.is_shooting && ! c.climb_goal && ! patrol->is_airborne() && ! patrol->is_stationed && c.land_timer <= 0.f && is_path_ended && to.length() > 0.5f && to.length() < 2.6f && height < 1.2f;
	if ( ! is_wanted )
	{
		if ( patrol->is_led ) { patrol->is_led = false; patrol->path.clear(); }
		return;
	}
	patrol->is_led = true;

	// 壁には入らず、床の無い所へは出ない（x と z を別々に進めて、横へすべる）
	Vector position = pos;
	const Vector step = to * ( ( std::min )( 1.f, 2.8f * dt / to.length() ) );
	for ( const Vector& move : { Vector( step.x(), 0.f, 0.f ), Vector( 0.f, 0.f, step.z() ) } )
	{
		const float length = move.length();
		if ( length < 1e-4f ) { continue; }
		const Vector next = position + move, body = Vector( 0.f, 0.8f, 0.f );
		if ( get_physics_manager()->ray_test( position + body, next + move * ( 0.3f / length ) + body ) || ! find_floor( next + Vector( 0.f, 0.6f, 0.f ), 1.05f ) ) { continue; }
		position = next;
	}
	core::math::Quaternion facing;
	facing.set_yaw_pitch_roll( std::atan2( to.x(), to.z() ), 0.f, 0.f );
	transform->transform.set_rotation( facing );
	transform->transform.set_position( position );
}

bool EnemyAiTestScene::can_reach( std::size_t index, const Vector& goal ) const
{
	std::vector< Vector > path;
	if ( ! navmesh_->find_path( enemies_[ index ]->get_component< TransformComponent >()->transform.get_position(), goal, path ) || path.empty() ) { return false; }

	// つながっていない所へは、途中までの道が返る
	const Vector rest = goal - path.back();
	const float height = goal.y() < 2.f ? 1.9f : 0.8f;    // 木箱や車の上なら、すぐ下まで行けばよい（そこから撃つ）
	return std::hypot( rest.x(), rest.z() ) < 1.6f && std::abs( rest.y() ) < height;
}

void EnemyAiTestScene::search_around( std::size_t index )
{
	auto& c = chase_enemies_[ index ];
	auto* perception = enemies_[ index ]->get_component< blue_sky::ecs::PerceptionComponent >();
	auto* transform  = enemies_[ index ]->get_component< TransformComponent >();
	const Vector pos = transform->transform.get_position();
	const float  dt  = get_time_manager()->get_delta_time();

	const Vector to_goal = perception->last_seen_position - pos;
	c.stuck_time = c.walk_speed < 0.1f ? c.stuck_time + dt : 0.f;
	if ( ( std::hypot( to_goal.x(), to_goal.z() ) > 1.f || std::abs( to_goal.y() ) > 1.f ) && c.stuck_time < 1.5f ) { return; }

	c.look_timer += dt;
	if ( c.peek < chase_hideouts_.size() )
	{
		// 隠れ場所の前に立って、中をのぞく。のぞき終わるまでに出れば、見られはするが、捕まらずに逃げられる
		constexpr float peek_time = 2.6f;
		const auto& h = chase_hideouts_[ c.peek ];
		const float goal = std::atan2( ( h.rect.min_x + h.rect.max_x ) * 0.5f - pos.x(), ( h.rect.min_z + h.rect.max_z ) * 0.5f - pos.z() );
		const Vector forward = transform->transform.forward();
		const float yaw = std::atan2( forward.x(), forward.z() );
		core::math::Quaternion turn;
		turn.set_yaw_pitch_roll( yaw + std::clamp( std::remainder( goal - yaw, 6.2831853f ), -5.f * dt, 5.f * dt ), 0.f, 0.f );
		transform->transform.set_rotation( turn );
		if ( c.look_timer <= dt * 1.5f ) { say( index, "comeout" ); }
		if ( c.look_timer < peek_time ) { return; }

		if ( hide_phase_ == HidePhase::Inside && hideout_ == c.peek )
		{
			attacker_ = index;
			alarm_cause_ = "隠れ場所をのぞかれた（同じ所に長く隠れていた）";
			respawn_player();
			return;
		}
	}
	else
	{
		// 着いた所で、ぐるりと見回す
		constexpr float look_time = 1.4f;
		core::math::Quaternion turn;
		turn.set_yaw_pitch_roll( std::atan2( transform->transform.forward().x(), transform->transform.forward().z() ) + 4.f * dt, 0.f, 0.f );
		transform->transform.set_rotation( turn );
		if ( c.look_timer < look_time ) { return; }
	}

	// 次は、最後に見た所の近くで、まだ見ていない所のうち、歩いて一番近い所。
	// 番号 : 地上の見る所 → 屋根の見る所 → 隠れ場所。追っていた相手を探すときだけ、隠れ場所の中も見る
	c.look_timer = c.stuck_time = 0.f;
	c.peek = SIZE_MAX;
	constexpr float search_radius = 9.f;
	const std::size_t roofs = chase_lookouts_.size(), hideouts = roofs + roof_lookouts_.size(), count = hideouts + ( c.was_chasing ? chase_hideouts_.size() : 0 );
	auto get_point = [&] ( std::size_t i )
	{
		if ( i < roofs )    { return chase_lookouts_[ i ]; }
		if ( i < hideouts ) { return roof_lookouts_[ i - roofs ]; }
		const auto& e = chase_hideouts_[ i - hideouts ].exit;
		return Vector( e.x, 0.f, e.z );
	};

	std::size_t best = count;
	float best_length = 16.f;
	std::vector< Vector > path;
	for ( std::size_t i = 0; i < count; ++i )
	{
		const Vector point = get_point( i );
		if ( std::hypot( point.x() - c.known_position.x(), point.z() - c.known_position.z() ) > search_radius || ( point.y() > 2.f ) != ( c.known_position.y() > 2.f ) ) { continue; }
		if ( std::find( c.searched.begin(), c.searched.end(), i ) != c.searched.end() || ! navmesh_->find_path( pos, point, path ) || path.empty() || ( path.back() - point ).length() > 1.2f ) { continue; }

		float length = 0.f;
		Vector from = pos;
		for ( const auto& p : path ) { length += ( p - from ).length(); from = p; }

		if ( i < hideouts && length < 1.5f ) { c.searched.push_back( i ); continue; }    // いま立っている所
		if ( i >= hideouts )
		{
			if ( c.search_time < 7.f ) { continue; }    // まず、まわりを見て回る。長く隠れているほど、中をのぞかれやすくなる
			length *= 0.5f;                             // その後は、隠れ場所を先に見る
		}
		if ( length < best_length ) { best = i; best_length = length; }
	}

	if ( best < count )
	{
		c.searched.push_back( best );
		if ( best >= hideouts ) { c.peek = best - hideouts; }
		perception->last_seen_position = get_point( best );
	}
}

void EnemyAiTestScene::update_sentry( std::size_t index )
{
	auto& c = chase_enemies_[ index ];
	auto* transform  = enemies_[ index ]->get_component< TransformComponent >();
	auto* perception = enemies_[ index ]->get_component< blue_sky::ecs::PerceptionComponent >();
	const auto state = enemies_[ index ]->get_component< blue_sky::ecs::AlertComponent >()->state;
	const float dt = get_time_manager()->get_delta_time();

	// ふだんは 14m 先まで。警戒している間は遠くまで見る
	const bool is_alert = state == ai::AlertState::Searching || state == ai::AlertState::Alarmed;
	perception->cone.view_distance = is_alert ? 20.f : 14.f;
	perception->cone.horizontal_half_fov = 0.7854f;

	// 見つけた相手（赤い灯の間）は、どこにいても追う。別の屋根なら板を渡るか跳び移り、地上なら飛び降りる。もう 1 体に知らされただけなら、屋根から見張る。探し終えたら、持ち場の屋根へ歩いて戻る（歩くのは PatrolSystem）
	{
		auto* patrol = enemies_[ index ]->get_component< blue_sky::ecs::PatrolComponent >();
		const Vector p = transform->transform.get_position();
		const bool is_home = p.y() > 4.f && sentry_area_.contains( p.x(), p.z(), 0.3f );
		const bool pursues = is_alert && c.since_detected < 100.f && ( c.known_position.y() > 2.f || c.was_chasing || state == ai::AlertState::Alarmed ) && c.is_reachable;
		if ( patrol->is_airborne() ) { return; }
		if ( pursues || ! is_home )
		{
			const auto& post = sentry_posts_[ c.post ].position;
			if ( patrol->is_stationed ) { patrol->path.clear(); patrol->waypoints = { Vector( post.x, post.y, post.z ) }; patrol->current = 0; }
			patrol->is_stationed = false;
			return;
		}
		patrol->is_stationed = true;
	}

	if ( perception->downed || c.is_aiming || alarm_hold_timer_ > 0.f || c.shot_hold_timer > 0.f ) { return; }

	Vector position = transform->transform.get_position();
	const Vector forward = transform->transform.forward();
	float yaw = std::atan2( forward.x(), forward.z() );
	float goal_yaw = yaw, turn_speed = 2.f;

	auto walk = [&] ( const Vector& goal, float speed )
	{
		Vector to = goal - position;
		to.set_y( 0.f );
		const float length = to.length();
		if ( length < 0.05f ) { return false; }

		// 煙突には入らない（x と z を別々に進めて、横へすべる）
		const Vector step = to * ( ( std::min )( 1.f, speed * dt / length ) );
		auto is_free = [&] ( const Vector& p ) { return ! get_physics_manager()->ray_test( position + Vector( 0.f, 0.8f, 0.f ), p + ( p - position ) * ( 0.4f / ( std::max )( 0.001f, ( p - position ).length() ) ) + Vector( 0.f, 0.8f, 0.f ) ); };
		if ( const Vector p = position + Vector( step.x(), 0.f, 0.f ); std::abs( step.x() ) > 1e-4f && is_free( p ) ) { position = p; }
		if ( const Vector p = position + Vector( 0.f, 0.f, step.z() ); std::abs( step.z() ) > 1e-4f && is_free( p ) ) { position = p; }
		return true;
	};

	if ( state == ai::AlertState::Unaware )
	{
		const auto& post = sentry_posts_[ c.post ];
		const Vector goal( post.position.x, post.position.y, post.position.z );
		if ( walk( goal, 1.8f ) )
		{
			goal_yaw = std::atan2( goal.x() - position.x(), goal.z() - position.z() );
		}
		else
		{
			c.post_timer += dt;
			goal_yaw = post.yaw + 0.35f * std::sin( c.post_timer * 1.3f );
			if ( c.post_timer >= post.stay ) { c.post = ( c.post + 1 ) % sentry_posts_.size(); c.post_timer = 0.f; }
		}
	}
	else
	{
		// 気づいた方を向き、そちらの屋根の端まで寄る。見失うと、左右を見回して探す
		const Vector target = perception->last_seen_position;
		goal_yaw = std::atan2( target.x() - position.x(), target.z() - position.z() );
		turn_speed = 5.f;
		if ( is_alert )
		{
			if ( c.since_detected > 1.f ) { goal_yaw += 0.7f * std::sin( c.since_detected * 1.6f ); }
			if ( ! perception->target_visible ) { walk( Vector( std::clamp( target.x(), sentry_area_.min_x, sentry_area_.max_x ), position.y(), std::clamp( target.z(), sentry_area_.min_z, sentry_area_.max_z ) ), 2.5f ); }
		}
	}

	yaw += std::clamp( std::remainder( goal_yaw - yaw, 6.2831853f ), -turn_speed * dt, turn_speed * dt );
	core::math::Quaternion q;
	q.set_yaw_pitch_roll( yaw, 0.f, 0.f );
	transform->transform.set_rotation( q );
	transform->transform.set_position( position );
}

void EnemyAiTestScene::update_chase_enemies()
{
	const float  dt   = get_time_manager()->get_delta_time();
	const Vector ppos = player_transform_->transform.get_position();
	if ( quiet_timer_ > 0.f ) { quiet_timer_ -= dt; }

	for ( std::size_t i = 0; i < chase_enemies_.size(); ++i )
	{
		auto& c = chase_enemies_[ i ];
		auto* alert      = enemies_[ i ]->get_component< blue_sky::ecs::AlertComponent >();
		auto* patrol     = enemies_[ i ]->get_component< blue_sky::ecs::PatrolComponent >();
		auto* perception = enemies_[ i ]->get_component< blue_sky::ecs::PerceptionComponent >();
		auto* transform  = enemies_[ i ]->get_component< TransformComponent >();
		update_enemy_footing( i );
		const Vector pos = transform->transform.get_position();
		const Vector eye = pos + Vector( 0.f, perception->eye_height, 0.f );

		// target の手前まで、さえぎる物が無いか
		auto is_clear = [&] ( const Vector& target )
		{
			const Vector to = target - eye;
			return to.length() <= 0.6f || ! get_physics_manager()->ray_test( eye, target - to * ( 0.6f / to.length() ) );
		};

		// 倒されても、しばらくすると起きる（先に倒しておけば終わり、にならないように）
		if ( perception->downed )
		{
			c.down_timer += dt;
			if ( c.down_timer >= 12.f )
			{
				perception->downed = false;
				carried_ = nullptr;
				perception->last_seen_position = c.known_position = pos;
				perception->has_last_seen = true;
				alert->awareness = 0.5f;
				say( i, "reboot" );
				c.prev_state = static_cast< int >( ai::AlertState::Suspicious );    // 起きてすぐ「なんだ？」を重ねない
			}
		}
		else
		{
			c.down_timer = 0.f;
			c.is_body_found = false;
		}

		c.since_detected += dt;
		bool is_roof_seen = false;

		if ( ! perception->downed )
		{
			// 地上 : 見る・聞くは PerceptionSystem がしている。どちらで気づいたかを、画面に出すために調べる
			if ( perception->target_visible && ( perception->last_seen_position - ppos ).length() < 0.5f )
			{
				c.since_detected = 0.f;
				c.known_position = ppos;
				if ( const auto floor = find_floor( ppos + Vector( 0.f, 0.3f, 0.f ), 8.f ) ) { c.known_position.set_y( * floor ); }    // 飛び降りる途中なら、着地する所
				auto is_seen = [&] ( const Vector& point ) { return ai::is_in_view_cone( eye, transform->transform.forward(), perception->cone, point ) && is_open_to_player( eye, point + Vector( 0.f, 0.1f, 0.f ) ); };
				const bool is_body_seen = is_seen( ppos ) || is_seen( ppos + player_->get_component< blue_sky::ecs::PerceivableComponent >()->body_offset );
				c.cause = is_body_seen ? ( c.is_sentry ? "屋根の見張りに見られた" : "姿を見られた" ) : noise_cause_;
			}

			else if ( perception->target_visible )
			{
				// 花火の音など。プレイヤーを追うのをやめて、そちらを見に行く
				// プレイヤーを見つけたわけではないので、赤（見つけて追っている）にはしない
				c.since_detected = 0.6f;
				c.known_position = Vector( perception->last_seen_position.x(), 0.f, perception->last_seen_position.z() );
				if ( const auto floor = find_floor( perception->last_seen_position + Vector( 0.f, 0.3f, 0.f ), 8.f ) ) { c.known_position.set_y( * floor ); }
				alert->awareness = 0.69f;
				alert->state = ai::AlertState::Searching;
				c.has_arrived = false;
				c.search_time = c.approach_time = c.stuck_time = 0.f;
				c.searched.clear();
				c.peek = SIZE_MAX;
			}

			// 仲間が倒れているのに気づいたら、そこを調べに行く。プレイヤーを追っている間は、そちらが先
			else if ( alert->state != ai::AlertState::Alarmed && c.since_detected > 3.f )
			{
				for ( std::size_t k = 0; k < chase_enemies_.size(); ++k )
				{
					if ( k == i || chase_enemies_[ k ].is_body_found || ! enemies_[ k ]->get_component< blue_sky::ecs::PerceptionComponent >()->downed ) { continue; }
					const Vector body = enemies_[ k ]->get_component< TransformComponent >()->transform.get_position();
					const Vector point = body + Vector( 0.f, 0.5f, 0.f );
					if ( ! ai::is_in_view_cone( eye, transform->transform.forward(), perception->cone, point ) || ! is_clear( point ) ) { continue; }

					chase_enemies_[ k ].is_body_found = true;
					blue_sky::debug_log( "[追いかけっこ] 倒れている仲間に気づいた" + string_t( c.is_sentry ? "（見張り）" : "" ) );
					c.since_detected = 0.6f;
					c.known_position = perception->last_seen_position = body;
					perception->has_last_seen = true;
					c.has_arrived = false;
					c.search_time = c.approach_time = c.stuck_time = 0.f;
					c.searched.clear();
					c.peek = SIZE_MAX;
					alert->awareness = 0.69f;
					alert->state = ai::AlertState::Searching;
				}
			}

			// 屋根 : ふだんは上を見ないが、警戒してからは屋根も探す。見えている間は、立ち止まって撃つ（屋根へ上がった敵は、地上と同じに前だけを見る）
			const bool is_searching = alert->state == ai::AlertState::Searching || alert->state == ai::AlertState::Alarmed;
			perception->cone.vertical_up_limit = is_searching ? 1.0472f : 0.3491f;    // 警戒している間は、すぐ上の木箱の上なども見上げる（ふだんは 20 度まで）
			if ( ppos.y() > 2.f )
			{
				const Vector chest = get_player_chest();
				const Vector to = chest - eye;
				is_roof_seen = ! c.is_sentry && pos.y() < 2.f && is_searching && to.length() <= perception->cone.view_distance * player_->get_component< blue_sky::ecs::PerceivableComponent >()->visibility && is_open_to_player( eye, chest );
				const bool is_heard = std::hypot( to.x(), to.z() ) < roof_noise_radius_;

				if ( is_roof_seen || is_heard )
				{
					c.since_detected = 0.f;
					c.known_position = ppos;
					if ( const auto floor = find_floor( ppos + Vector( 0.f, 0.3f, 0.f ), 8.f ) ) { c.known_position.set_y( * floor ); }
					c.cause = is_roof_seen ? "屋根にいる姿を見られた" : "屋根の足音を聞かれた";
					alert->awareness = ( std::min )( 1.f, alert->awareness + alert->gain_per_sec * dt );
					perception->last_seen_position = ppos;
					perception->has_last_seen = true;
				}

				if ( is_roof_seen )
				{
					perception->target_visible = true;    // update_combat が撃つ
					core::math::Quaternion q;
					q.set_yaw_pitch_roll( std::atan2( to.x(), to.z() ), 0.f, 0.f );
					transform->transform.set_rotation( q );
				}
			}

			// 最後に見た所まで、歩いて行けるか（屋根へは、外階段か板から上がる）
			const bool knows = c.since_detected < 100.f;
			if ( is_searching && knows && ( c.known_position - c.reach_position ).length() > 1.f )
			{
				c.reach_position = c.known_position;
				c.climb_goal = find_climb_goal( i, c.known_position );
				c.is_reachable = can_reach( i, c.climb_goal.value_or( c.known_position ) );
			}

			// 屋根にいると知ったら、上がってくる。上がれない屋根なら、そこが見える所へ回って撃つ
			const bool is_on_roof = c.known_position.y() > 2.f;
			if ( ! c.is_sentry && is_searching && ! is_roof_seen && is_on_roof && knows && pos.y() < 2.f && ! c.is_reachable )
			{
				perception->last_seen_position = find_lookout( c.known_position, pos );
			}

			// 探す : 最後に見聞きした所まで、時間をかけてでも必ず行く。着いたら、まわりと隠れ場所を見て回る。それでも見つからなければ、あきらめて元の巡回に戻る
			if ( alert->state == ai::AlertState::Searching && c.since_detected > 0.f )
			{
				constexpr float give_up_time = 22.f, approach_limit = 40.f;
				if ( c.since_detected <= dt * 1.5f ) { c.has_arrived = false; c.search_time = c.approach_time = c.stuck_time = 0.f; c.searched.clear(); c.peek = SIZE_MAX; }    // たったいま見失った

				const bool can_walk_there = c.is_reachable && ( ! c.is_sentry || is_on_roof || c.was_chasing );    // 見張りが地面まで降りるのは、自分で見つけた相手を追うときだけ
				if ( ! c.has_arrived )
				{
					if ( can_walk_there && knows ) { perception->last_seen_position = c.climb_goal.value_or( c.known_position ); }
					const Vector to_goal = perception->last_seen_position - pos;
					c.approach_time += dt;
					c.stuck_time = c.walk_speed < 0.1f ? c.stuck_time + dt : 0.f;    // 壁ぎわなど、そこまでは寄れない所
					c.has_arrived = ( std::hypot( to_goal.x(), to_goal.z() ) < 1.f && std::abs( to_goal.y() ) < 1.f ) || c.stuck_time > 1.5f || c.approach_time > approach_limit;
					if ( c.has_arrived && can_walk_there ) { perception->last_seen_position = pos; }
				}
				else { c.search_time += dt; }

				if ( c.search_time < give_up_time )
				{
					alert->awareness = ( std::max )( alert->awareness, 0.55f );
					alert->search_timer = alert->search_duration;
					if ( c.has_arrived && ( can_walk_there || ( ! c.is_sentry && ! is_on_roof ) ) ) { search_around( i ); }
				}
				else
				{
					alert->awareness = 0.f;
				}
			}
			else if ( alert->state != ai::AlertState::Searching )
			{
				c.search_time = c.approach_time = c.stuck_time = 0.f;
				c.has_arrived = false;
				c.peek = SIZE_MAX;
				c.look_timer = 0.f;
				c.searched.clear();
			}

			// 入口の前から、台の方を向いて少し見ていると、品物が無いのに気づく（背を向けて通り過ぎるだけなら気づかない）
			if ( ! c.is_sentry && has_item_ && ! is_alarm_raised_ && ( item_position_ - pos ).length() < 5.2f
				&& ai::is_in_view_cone( eye, transform->transform.forward(), perception->cone, item_position_ ) && is_clear( item_position_ ) )
			{
				c.empty_time += dt;
				if ( c.empty_time > 1.f ) { raise_alarm( "品物が無いのに気づかれた", item_position_ ); }
			}
			else
			{
				c.empty_time = ( std::max )( 0.f, c.empty_time - dt );
			}
		}

		// 赤い灯（見つけて追っている）の間は、連射しているとき以外は、必ず相手のいる所へ進む
		if ( alert->state == ai::AlertState::Alarmed && ! perception->downed )
		{
			if ( c.is_reachable && c.since_detected < 100.f ) { perception->last_seen_position = c.climb_goal.value_or( c.known_position ); }
			lead_enemy( i );

			if ( ( pos - c.stall_position ).length() > 0.6f || c.is_shooting || alarm_hold_timer_ > 0.f )
			{
				c.stall_position = pos;
				c.stall_time = 0.f;
				c.is_stall_logged = false;
			}
			c.stall_time += dt;

			// 構えては見失うのを繰り返して進めないなら、しばらく構えずに詰め寄る
			if ( c.stall_time > 2.2f && ! c.is_shooting && c.no_aim_timer <= 0.f ) { c.no_aim_timer = 1.5f; }

			// 最後に見た所へ着いたのに見えないなら、赤いまま立っていないで、探しはじめる
			const Vector to_goal = perception->last_seen_position - pos;
			const bool is_there = std::hypot( to_goal.x(), to_goal.z() ) < 1.f && std::abs( to_goal.y() ) < 1.9f;
			if ( c.since_detected > 0.3f && ( is_there || c.stall_time > 2.f ) && ! ( is_hide_seen_ && hide_phase_ != HidePhase::None ) )
			{
				alert->awareness = ( std::min )( alert->awareness, 0.69f );
				alert->state = ai::AlertState::Searching;
			}

			if ( c.stall_time > 2.5f && ! c.is_stall_logged )
			{
				c.is_stall_logged = true;
				char text[ 400 ];
				sprintf_s( text, "[追いかけっこ] 赤い敵が進んでいない : %s　敵 %.1f, %.1f, %.1f　自分 %.1f, %.1f, %.1f　向かう所 %.1f, %.1f, %.1f　行ける %d　見える %d　速さ %.1f　構え %.1f　撃った後 %.1f　道 %zu/%zu　持ち場 %d　落下 %d　隠れ %d",
					c.is_sentry ? "見張り" : "路地", pos.x(), pos.y(), pos.z(), ppos.x(), ppos.y(), ppos.z(), perception->last_seen_position.x(), perception->last_seen_position.y(), perception->last_seen_position.z(),
					c.is_reachable, perception->target_visible, patrol->move_speed, c.aim_timer, c.shot_hold_timer, patrol->current_path_point, patrol->path.size(), patrol->is_stationed, patrol->is_airborne(), static_cast< int >( hide_phase_ ) );
				blue_sky::debug_log( text );
			}
		}
		else
		{
			c.stall_position = pos;
			c.stall_time = 0.f;
			c.is_stall_logged = false;
			if ( patrol->is_led ) { patrol->is_led = false; patrol->path.clear(); }
		}

		// プレイヤーの速さは ChaseRun.h（歩き 3m/s・走り 5m/s・品物を持つと 4.7m/s）。歩くと追いつかれ、走ると少しずつ離せる（が、足音が聞こえる）
		switch ( alert->state )
		{
		case ai::AlertState::Alarmed:   patrol->move_speed = hurt_timer_ > 0.f ? chase_run::wary_chaser_speed : chase_run::chaser_speed; patrol->turn_speed = 8.f; break;    // 撃った後は用心して近づく
		case ai::AlertState::Searching: patrol->move_speed = 2.8f; patrol->turn_speed = 5.f; break;    // 用心して、ゆっくり近づく。歩き（3m/s）でも、別の所へ移れる
		default:                        patrol->move_speed = 2.2f; patrol->turn_speed = 3.f; break;
		}
		if ( c.is_shooting ) { patrol->move_speed = 0.f; }                     // 弾が届く間は、足を止めて撃つ
		else if ( c.shot_hold_timer > 0.f ) { patrol->move_speed = 2.6f; }    // 撃ち終えて、銃を下ろしながら追いはじめる
		if ( alarm_hold_timer_ > 0.f || c.land_timer > 0.f ) { patrol->move_speed = 0.f; }

		if ( c.is_sentry ) { update_sentry( i ); }

		// 足音（進んだ距離で鳴らすので、速く追ってくるほど間隔が詰まる）
		const float walked = patrol->is_airborne() ? 0.f : ( pos - c.prev_position ).length();
		c.step_distance += walked;
		c.walked += walked;
		c.walk_speed += ( ( std::min )( 1.f, walked / ( std::max )( 0.001f, dt ) / 2.f ) - c.walk_speed ) * ( std::min )( 1.f, dt * 6.f );
		c.prev_position = pos;
		if ( c.step_distance >= 1.4f )
		{
			c.step_distance = 0.f;
			play_sound_3d( get_enemy_sound( ++c.step_count % 2 ? "step1" : "step2", i ).c_str(), pos );
		}

		// 状態が変わったとき（見つかった音は update_combat が鳴らす）
		const int alarmed = static_cast< int >( ai::AlertState::Alarmed );
		const int state   = static_cast< int >( alert->state );
		const string_t chasing_name = get_enemy_sound( "chasing", i );
		auto* chasing = c.is_sentry ? nullptr : resolve( get_sound_manager()->get_sound_handle( chasing_name.c_str() ), chasing_name.c_str() );

		if ( c.prev_state == 0 && state > 0 && state < alarmed )
		{
			say( i, "what" );
		}
		if ( c.prev_state != alarmed && state == alarmed )
		{
			if ( chasing ) { chasing->play( true ); }
			c.was_chasing = true;
			c.react_timer = 0.6f;

			// 「見つけた！」の声で、もう 1 体にも場所が伝わる
			if ( c.since_detected < 0.5f )
			{
				for ( std::size_t k = 0; k < chase_enemies_.size(); ++k )
				{
					auto* heard = enemies_[ k ]->get_component< blue_sky::ecs::PerceptionComponent >();
					if ( k == i || heard->downed || chase_enemies_[ k ].since_detected < 0.5f ) { continue; }
					heard->last_seen_position = chase_enemies_[ k ].known_position = c.known_position;
					heard->has_last_seen = true;
					chase_enemies_[ k ].since_detected = 0.f;
					auto* other = enemies_[ k ]->get_component< blue_sky::ecs::AlertComponent >();
					other->awareness = ( std::max )( other->awareness, 0.65f );
				}
			}
			if ( c.since_detected < 0.5f )    { say( i, "found" ); }
			else if ( c.empty_time > 0.f )    { say( i, "stolen" ); }
			else if ( quiet_timer_ <= 0.f )   { say( i, "what" ); }    // もう 1 体の声や警報で気づいた。同時にはしゃべらない

			// 花火などに気づいただけなら、警報は鳴らさない
			if ( c.since_detected < 0.5f )
			{
				alarm_cause_ = c.cause;
				if ( is_alarm_raised_ ) { blue_sky::debug_log( "[追いかけっこ] また見つかった : " + c.cause ); }
				raise_alarm( c.cause, c.known_position );
			}
		}
		if ( c.prev_state > 0 && state == 0 && ! perception->downed )
		{
			say( i, c.was_chasing ? "giveup" : "mistake" );    // 追った後なら「いない…戻ろう」、あやしんだだけなら「気のせいか」
			c.was_chasing = false;
			blue_sky::debug_log( "[追いかけっこ] 敵があきらめて、巡回に戻った" + string_t( c.is_sentry ? "（見張り）" : "" ) );
		}
		if ( c.prev_state == alarmed && state != alarmed )
		{
			if ( chasing ) { chasing->stop(); }
			blue_sky::debug_log( "[追いかけっこ] 敵が見失った" + string_t( c.is_sentry ? "（見張り）" : "" ) );
			if ( ! perception->downed ) { say( i, "lost" ); }
		}
		c.prev_state = state;
		update_enemy_voice( i );

		if ( chasing && state == alarmed ) { chasing->set_3d_position( pos.x(), pos.y() + 1.f, pos.z() ); }

		if ( auto* shader = get_graphics_manager()->resolve_shader( c.shader ) )
		{
			// 体の色は変えない（状態は、灯と動きで示す）
			shader->set_color( "color", get_glow_color( Color::White, glow_[ 1 + i ] ) );
		}
	}
}

string_t EnemyAiTestScene::get_chase_text() const
{
	std::stringstream ss;

	if ( escaped_timer_ > 0.f )     { ss << ( is_quiet_escape_ ? "気づかれずに盗み出した！" : "逃げ切った！" ) << " もう一度、別の道でも盗めます\n"; }
	else if ( caught_flash_ > 0.f ) { ss << caught_text_ << "\n"; }
	else if ( gate_timer_ > 0.f )   { ss << "警報 : " << alarm_cause_ << "！　門が開くまで あと " << static_cast< int >( std::ceil( gate_timer_ ) ) << " 秒\n"; }
	else if ( has_item_ && is_alarm_raised_ ) { ss << "門が開いた！ 緑の柱の門（3 か所のどれでも）から外へ\n"; }
	else if ( has_item_ )           { ss << "盗んだ。まだ気づかれていない。見つからないように、緑の柱の門から外へ\n"; }
	else if ( is_alarm_raised_ )    { ss << "赤い塔の下の建物から、黄色い品物を盗め（仕掛けは切れた）\n"; }
	else                            { ss << "赤い塔の下の建物から、黄色い品物を盗め。赤い光と赤い床に触れると警報が鳴る\n"; }

	ss << "体力 " << static_cast< int >( player_hp_ ) << ( slow_timer_ > 0.f ? "（足が鈍っている）" : "" );
	if ( fps_player_->fly_enabled ) { ss << "　燃料 " << static_cast< int >( fps_player_->fly_fuel * 100.f ) << "%"; }


	return ss.str();
}

void EnemyAiTestScene::update_umbrella()
{
	if ( ! fps_player_ )
	{
		return;
	}

	// 接地したら閉じる（次の落下ではまた 1 個必要）。
	// is_grounded は System が出すので 1 フレーム前の値だが、開閉の判断には十分。
	if ( fps_player_->is_grounded )
	{
		fps_player_->umbrella_open = false;
		return;
	}

	// 空中で B（右クリック）を押している間だけ開く。閉→開になる瞬間に 1 個消費する。
	// press で見るのは、地上で構えたまま縁から踏み出す（＝空中に出た瞬間に開く）ため。
	if ( stage_kind_ == StageKind::Chase ? chase_input_.use_held && chase_item_ == ChaseItem::Umbrella : get_input()->press( core::input::Button::B ) )
	{
		if ( ! fps_player_->umbrella_open && umbrella_count_ > 0 )
		{
			--umbrella_count_;
			fps_player_->umbrella_open = true;
			play_sound( "umbrella" );   // 傘を開く
		}
	}
	else
	{
		fps_player_->umbrella_open = false;
	}
}

void EnemyAiTestScene::update_fall_damage()
{
	if ( ! fps_player_ )
	{
		return;
	}

	if ( fall_flash_ > 0.f )
	{
		fall_flash_ -= get_time_manager()->get_delta_time();
	}

	const float impact = fps_player_->landing_impact;

	// 段ボールの束に落ちたら、けがをせず、そのまま隠れる
	if ( stage_kind_ == StageKind::Chase && impact > 3.f && hide_phase_ == HidePhase::None )
	{
		const Vector ppos = player_transform_->transform.get_position();
		for ( std::size_t i = 0; i < chase_hideouts_.size(); ++i )
		{
			if ( chase_hideouts_[ i ].is_soft && ppos.y() < 1.f && chase_hideouts_[ i ].rect.contains( ppos.x(), ppos.z(), 0.2f ) )
			{
				begin_hiding( i );
				return;
			}
		}
	}

	// 着地音: 実際に落ちてからの着地だけ（階段の小さな段差では鳴らさないよう閾値）。
	if ( impact > 3.f )
	{
		play_sound( "land" );
	}

	// 傘を開いていれば終端速度（3m/s）で着地するので、必ず無傷側に入る。
	if ( impact <= fall_safe_speed_ )
	{
		return;
	}

	// 無傷速度〜致死速度を線形補間して HP を削る（致死速度なら満タンからでも死ぬ）。
	const float t = ( impact - fall_safe_speed_ ) / ( std::max )( 0.01f, fall_lethal_speed_ - fall_safe_speed_ );
	player_hp_  = ( std::max )( 0.f, player_hp_ - player_hp_max_ * ( std::min )( t, 1.f ) );
	fall_flash_ = 0.5f;
	play_sound( "hit" );   // 落下ダメージ

	if ( player_hp_ <= 0.f )
	{
		respawn_player();   // ここで "down" が鳴る
	}
}

void EnemyAiTestScene::play_sound_3d( const char* sound_name, const Vector& pos )
{
	// 事前ロード済みの 3D 音を、ワールド座標を与えてワンショット再生（方向＋距離）。
	// ハンドルから引き、引けなければ鳴らさない（理由は Scene::resolve が名前ごとに 1 回だけログに出す）
	if ( auto* s = resolve( get_sound_manager()->get_sound_handle( sound_name ), sound_name ) )
	{
		s->set_3d_position( pos.x(), pos.y(), pos.z() );
		s->play( false );
	}
}

void EnemyAiTestScene::teleport_player( const Vector& feet )
{
	// 剛体の原点は足元から offset ぶん上。速度・力は消して起こす（瞬間移動・リスポーン用）
	if ( auto* rb = player_->get_component< RigidBodyComponent >(); rb && rb->handle.is_valid() )
	{
		core::math::Transform t;
		t.set_identity();
		t.set_position( feet + rb->offset );

		rb->handle.set_world_transform( t );
		rb->handle.set_motion_state_transform( t );
		rb->handle.set_linear_velocity( Vector( 0.f, 0.f, 0.f ) );
		rb->handle.set_angular_velocity( Vector( 0.f, 0.f, 0.f ) );
		rb->handle.clear_forces();
		rb->handle.activate( true );
	}

	player_transform_->transform.set_position( feet );
}

void EnemyAiTestScene::update_firework()
{
	auto* t  = firework_->get_component< TransformComponent >();
	auto* pv = firework_->get_component< blue_sky::ecs::PerceivableComponent >();
	if ( ! t || ! pv )
	{
		return;
	}

	// 投擲（Q）: プレイヤーの水平前方 8m 地点に花火を出して発音させる
	if ( stage_kind_ == StageKind::Chase ? is_chase_item_used( ChaseItem::Firework ) : get_input()->push( core::input::Button::L ) )
	{
		const float  yaw = fps_player_ ? fps_player_->yaw : 0.f;
		const Vector fwd( std::sin( yaw ), 0.f, std::cos( yaw ) );
		Vector land = player_transform_->transform.get_position() + fwd * 8.f;
		land.set_y( 0.2f );
		if ( stage_kind_ == StageKind::Chase ) { land = Vector( throw_to_.x(), 0.2f, throw_to_.z() ); }

		t->transform.set_position( land );
		pv->emitting_noise = true;
		firework_timer_    = 3.0f;
		play_sound_3d( "firework", land );   // 花火（陽動・投擲地点で鳴る）
	}

	// 発音タイマ。尽きたら無音にして地下へ退避（視界にも入らないように）。
	if ( firework_timer_ > 0.f )
	{
		firework_timer_ -= get_time_manager()->get_delta_time();
		if ( firework_timer_ <= 0.f )
		{
			pv->emitting_noise = false;
			t->transform.set_position( Vector( 0.f, -1000.f, 0.f ) );
		}
	}
}

void EnemyAiTestScene::update_smoke()
{
	auto* t = smoke_->get_component< TransformComponent >();
	if ( ! t )
	{
		return;
	}

	// 投擲（E）: プレイヤーの水平前方 8m に煙玉を出す
	if ( stage_kind_ == StageKind::Chase ? is_chase_item_used( ChaseItem::Smoke ) : get_input()->push( core::input::Button::R ) )
	{
		const float  yaw = fps_player_ ? fps_player_->yaw : 0.f;
		const Vector fwd( std::sin( yaw ), 0.f, std::cos( yaw ) );
		Vector land = player_transform_->transform.get_position() + fwd * 8.f;
		land.set_y( 1.2f ); // 目の高さ付近を覆う
		if ( stage_kind_ == StageKind::Chase ) { land = Vector( throw_to_.x(), throw_to_.y() - 0.2f + chase_smoke::height, throw_to_.z() ); }
		t->transform.set_position( land );
		smoke_timer_ = 5.0f;
		if ( stage_kind_ == StageKind::Chase )
		{
			// 遮る球は 1 つだけなので、前の煙は薄れさせる
			auto* last = smoke_effect_ ? get_entity_manager()->find( *smoke_effect_ ) : nullptr;
			if ( last ) { last->get_component< blue_sky::ecs::ParticleEffectComponent >()->fade_time = 0.6f; }

			auto* smoke = get_entity_manager()->create_entity();
			auto* smoke_transform = smoke->add_component< TransformComponent >();
			smoke_transform->transform.set_identity();
			smoke_transform->transform.set_position( land );
			auto* effect = smoke->add_component< blue_sky::ecs::ParticleEffectComponent >();
			effect->setting = & chase_smoke::get_setting();
			effect->ignored_entity = static_cast< core::ecs::EntityId >( player_->get_id() );
			smoke_effect_ = static_cast< core::ecs::EntityId >( smoke->get_id() );
		}
		play_sound_3d( "smoke", land );   // 煙玉（投擲地点で鳴る）
	}

	// 有効タイマ。尽きたら地下へ退避（視線を遮らないように）。
	if ( smoke_timer_ > 0.f )
	{
		smoke_timer_ -= get_time_manager()->get_delta_time();
		if ( smoke_timer_ <= 0.f )
		{
			t->transform.set_position( Vector( 0.f, -1000.f, 0.f ) );
		}
	}
}

void EnemyAiTestScene::try_neutralize()
{
	auto* input = get_input();

	// 運搬中の死体はプレイヤーの前方に追従（毎フレーム・引きずる高さ）
	if ( carried_ )
	{
		if ( auto* ct = carried_->get_component< TransformComponent >() )
		{
			const float  yaw = fps_player_ ? fps_player_->yaw : 0.f;
			const Vector fwd( std::sin( yaw ), 0.f, std::cos( yaw ) );
			Vector p = player_transform_->transform.get_position() + fwd * 1.2f;
			p.set_y( 0.3f );
			ct->transform.set_position( p );
		}
	}

	if ( stage_kind_ == StageKind::Chase ? ! chase_input_.interact : ! input->push( core::input::Button::L2 ) )
	{
		return; // Z が押された瞬間だけアクション
	}

	if ( stage_kind_ == StageKind::Chase )
	{
		if ( chase_focus_ == ChaseFocus::Leave )   { toggle_hiding(); return; }
		if ( chase_focus_ == ChaseFocus::Hideout ) { begin_hiding( focus_hideout_ ); return; }
		if ( chase_focus_ == ChaseFocus::Item || chase_focus_ == ChaseFocus::None ) { return; }    // 盗むのは update_chase_item
	}

	// 運搬中なら Z でその場にドロップ
	if ( carried_ )
	{
		carried_ = nullptr;
		return;
	}

	const Vector ppos = player_transform_->transform.get_position();

	// 近くのダウン敵がいれば拾って運搬開始（＝死体隠しの移動手段）
	{
		constexpr float pickup_reach = 2.0f;
		core::ecs::Entity* pick = nullptr;
		float best_pick = pickup_reach;
		for ( auto* e : enemies_ )
		{
			if ( stage_kind_ == StageKind::Chase && e != enemies_[ focus_enemy_ ] ) { continue; }
			auto* perc = e->get_component< blue_sky::ecs::PerceptionComponent >();
			auto* et   = e->get_component< TransformComponent >();
			if ( ! perc || ! et || ! perc->downed )
			{
				continue;
			}
			Vector d = et->transform.get_position() - ppos;
			d.set_y( 0.f );
			if ( d.length() < best_pick ) { best_pick = d.length(); pick = e; }
		}
		if ( pick )
		{
			carried_ = pick;
			return;
		}
	}

	// 背後・近接の生きた敵を無力化
	constexpr float reach = 2.5f;
	core::ecs::Entity* best = nullptr;
	float best_dist = reach;

	for ( auto* e : enemies_ )
	{
		if ( stage_kind_ == StageKind::Chase && e != enemies_[ focus_enemy_ ] ) { continue; }
		auto* perc = e->get_component< blue_sky::ecs::PerceptionComponent >();
		auto* et   = e->get_component< TransformComponent >();
		if ( ! perc || ! et || perc->downed )
		{
			continue;
		}

		const Vector epos = et->transform.get_position();
		Vector to_player = ppos - epos;
		to_player.set_y( 0.f );
		const float d = to_player.length();
		if ( d > reach || d < 1e-3f )
		{
			continue;
		}

		// プレイヤーが敵の背後にいるか（敵前方と 敵→プレイヤー が逆向き）
		Vector fwd = et->transform.forward();
		fwd.set_y( 0.f );
		const float flen = fwd.length();
		if ( flen < 1e-3f )
		{
			continue;
		}
		const float along = fwd.dot( to_player ) / ( flen * d ); // -1(真後ろ)..1(正面)
		if ( along > -0.2f )
		{
			continue; // 背後ではない
		}

		if ( d < best_dist )
		{
			best_dist = d;
			best = e;
		}
	}

	if ( ! best )
	{
		return;
	}

	// ダウンさせる: 停止・知覚停止し、他の敵に「発見される対象」になる
	auto* perc  = best->get_component< blue_sky::ecs::PerceptionComponent >();
	auto* alert = best->get_component< blue_sky::ecs::AlertComponent >();
	perc->downed = true;
	if ( auto* bt = best->get_component< TransformComponent >() )
	{
		if ( stage_kind_ == StageKind::Chase ) { stop_enemy_sound( chase_enemies_[ focus_enemy_ ].voice.empty() ? "chasing" : chase_enemies_[ focus_enemy_ ].voice.c_str(), focus_enemy_ ); }    // しゃべりかけた言葉が切れる
		play_sound_3d( "neutralize", bt->transform.get_position() );   // 無力化（対象の敵の位置で鳴る）
	}
	if ( alert )
	{
		alert->awareness = 0.f;
		alert->state     = ai::AlertState::Unaware;
	}

	// 追いかけっこでは、倒れた敵を「見つける対象」にしない。起きた後も残り、もう 1 体が仲間を見つけ続けて、プレイヤーを追わなくなる
	// （倒れているのに気づく所は update_chase_enemies）
	if ( stage_kind_ == StageKind::Chase ) { return; }

	// Perceivable を付与（音は出さない＝視認でのみ発見される）。既にあれば何もしない。
	if ( ! best->get_component< blue_sky::ecs::PerceivableComponent >() )
	{
		auto* pv = best->add_component< blue_sky::ecs::PerceivableComponent >();
		pv->emitting_noise = false;
		pv->noise_loudness = 0.f;
	}
}

void EnemyAiTestScene::draw_debug()
{
	auto* dd = get_debug_draw();
	if ( ! dd )
	{
		return;
	}

	// 追いかけっこでは、敵の視界や道筋の線を出さない（世界観を壊す。敵の様子は、体の色・腕・音で伝える）
	const bool shows_ai = stage_kind_ != StageKind::Chase;

	for ( std::size_t enemy_index = 0; shows_ai && enemy_index < enemies_.size(); ++enemy_index )
	{
		auto* e = enemies_[ enemy_index ];
		auto* transform  = e->get_component< TransformComponent >();
		auto* perception = e->get_component< blue_sky::ecs::PerceptionComponent >();
		auto* alert      = e->get_component< blue_sky::ecs::AlertComponent >();
		auto* patrol     = e->get_component< blue_sky::ecs::PatrolComponent >();
		if ( ! transform || ! perception || ! alert )
		{
			continue;
		}

		// 無力化された敵は錐を描かず、ダウン表示（青い X）のみ
		if ( perception->downed )
		{
			const Vector dp = transform->transform.get_position();
			const core::Vector down_col( 0.2f, 0.5f, 1.f );
			dd->draw_line( dp + Vector( -0.6f, 0.1f, -0.6f ), dp + Vector( 0.6f, 0.1f, 0.6f ), down_col );
			dd->draw_line( dp + Vector( -0.6f, 0.1f,  0.6f ), dp + Vector( 0.6f, 0.1f, -0.6f ), down_col );
			continue;
		}

		const Vector pos     = transform->transform.get_position();
		const Vector forward = transform->transform.forward();
		const core::Vector col  = state_color( alert->state );

		// 視界錐は「床に投影した扇」として描く。
		// 目の高さの水平な扇だと、同じ目線高さの FPS 視点からは真横＝1本の線に見えて
		// 三角形が判別できないため、地面すれすれに描いて見下ろす形で扇が見えるようにする。
		const float floor_y = 0.05f; // 地面のわずか上（z-fighting 回避）
		const Vector apex( pos.x(), floor_y, pos.z() );
		const float  base = std::atan2( forward.x(), forward.z() );
		const float  half = perception->cone.horizontal_half_fov;
		const float  dist = perception->cone.view_distance;
		const int    N    = 12;
		Vector prev_end;
		for ( int i = 0; i <= N; ++i )
		{
			const float a = base - half + ( 2.f * half ) * static_cast< float >( i ) / N;
			const Vector dir( std::sin( a ), 0.f, std::cos( a ) );
			const Vector end = apex + dir * dist;

			dd->draw_line( apex, end, col );         // 稜線（床）
			if ( i > 0 )
			{
				dd->draw_line( prev_end, end, col ); // 弧（床）
			}
			prev_end = end;
		}
		// 敵の体と扇をつなぐ縦線（足元→目の高さ）。錐の原点が敵だと分かるように。
		dd->draw_line( apex, pos + Vector( 0.f, perception->eye_height, 0.f ), col );

		// 対空だけ、上方許容角の境界（斜め上に開く錐）も描く。床の扇だけでは「どこまで上を
		// 見るか」が分からず、対空の真上が死角であることも読めないため。
		if ( enemy_kinds_[ enemy_index ] == EnemyKind::AntiAir )
		{
			const Vector eye = pos + Vector( 0.f, perception->eye_height, 0.f );
			const float  el  = perception->cone.vertical_up_limit;
			const float  ce  = std::cos( el );
			const float  se  = std::sin( el );
			const int    K   = 8;
			Vector prev_up;
			for ( int i = 0; i <= K; ++i )
			{
				const float a = base - half + ( 2.f * half ) * static_cast< float >( i ) / K;
				const Vector end = eye + Vector( std::sin( a ) * ce, se, std::cos( a ) * ce ) * dist;

				dd->draw_line( eye, end, col );
				if ( i > 0 )
				{
					dd->draw_line( prev_up, end, col );
				}
				prev_up = end;
			}
		}

		// 正面マーカ（白い矢印＝鼻）。箱のどちらが前かを一目で分かるように前方へ突き出す。
		// 状態色（黄/橙/赤/灰）と区別するため固定の白にする。
		{
			const core::Vector nose_col( 1.f, 1.f, 1.f );
			const Vector chest = pos + Vector( 0.f, 0.6f, 0.f );  // 箱の胸の高さ
			const Vector tip   = chest + forward * 1.2f;          // 前方へ伸ばす
			const Vector side( forward.z(), 0.f, -forward.x() );  // forward の水平右手
			dd->draw_line( chest, tip, nose_col );
			dd->draw_line( tip, tip - forward * 0.35f + side * 0.28f, nose_col );  // 矢じり
			dd->draw_line( tip, tip - forward * 0.35f - side * 0.28f, nose_col );
		}

		// 可聴半径（薄い円・床）。聴覚の届く範囲。
		{
			const core::Vector hear_col( 0.30f, 0.30f, 0.38f );
			const float hr = perception->hearing_radius;
			const int   M  = 24;
			Vector prev_h;
			for ( int i = 0; i <= M; ++i )
			{
				const float a = 6.28318531f * static_cast< float >( i ) / M;
				const Vector p( pos.x() + std::sin( a ) * hr, floor_y, pos.z() + std::cos( a ) * hr );
				if ( i > 0 )
				{
					dd->draw_line( prev_h, p, hear_col );
				}
				prev_h = p;
			}
		}

		// パトロール経路（薄い青の折れ線・床）
		if ( patrol && patrol->waypoints.size() >= 2 )
		{
			const core::Vector path_col( 0.2f, 0.4f, 1.f );
			for ( std::size_t i = 0; i < patrol->waypoints.size(); ++i )
			{
				Vector a = patrol->waypoints[ i ];
				Vector b = patrol->waypoints[ ( i + 1 ) % patrol->waypoints.size() ];
				a.set_y( floor_y );
				b.set_y( floor_y );
				dd->draw_line( a, b, path_col );
			}
		}

		// 現在たどっている navmesh 経路（マゼンタ）
		if ( patrol && patrol->path.size() >= 2 )
		{
			const core::Vector nav_path_col( 1.f, 0.2f, 0.9f );
			for ( std::size_t i = 0; i + 1 < patrol->path.size(); ++i )
			{
				dd->draw_line( patrol->path[ i ], patrol->path[ i + 1 ], nav_path_col );
			}
		}

		// 最終視認地点（警戒中のみ、状態色の縦十字）
		if ( perception->has_last_seen && alert->state != ai::AlertState::Unaware )
		{
			const Vector p = perception->last_seen_position;
			dd->draw_line( p - Vector( 0.5f, 0.f, 0.f ), p + Vector( 0.5f, 0.f, 0.f ), col );
			dd->draw_line( p - Vector( 0.f, 0.f, 0.5f ), p + Vector( 0.f, 0.f, 0.5f ), col );
			dd->draw_line( p, p + Vector( 0.f, 2.f, 0.f ), col );
		}
	}

	// 花火（陽動）の音源マーカー（オレンジ）
	if ( firework_timer_ > 0.f )
	{
		if ( auto* t = firework_->get_component< TransformComponent >() )
		{
			const Vector p = t->transform.get_position();
			const core::Vector fw_col( 1.f, 0.6f, 0.f );
			dd->draw_line( p - Vector( 0.6f, 0.f, 0.f ), p + Vector( 0.6f, 0.f, 0.f ), fw_col );
			dd->draw_line( p - Vector( 0.f, 0.f, 0.6f ), p + Vector( 0.f, 0.f, 0.6f ), fw_col );
			dd->draw_line( p, p + Vector( 0.f, 1.5f, 0.f ), fw_col );
		}
	}

	// 煙玉（視線を遮る球）を薄いグレーの円で描画（追いかけっこでは ParticleEffectSystem が煙を描く）
	if ( smoke_timer_ > 0.f && shows_ai )
	{
		auto* t  = smoke_->get_component< TransformComponent >();
		auto* sm = smoke_->get_component< blue_sky::ecs::SmokeComponent >();
		if ( t && sm )
		{
			const Vector c = t->transform.get_position();
			const float  r = sm->radius;
			const core::Vector sm_col( 0.70f, 0.70f, 0.75f );
			const int M = 20;
			Vector prev_s;
			for ( int i = 0; i <= M; ++i )
			{
				const float a = 6.28318531f * static_cast< float >( i ) / M;
				const Vector p( c.x() + std::sin( a ) * r, c.y(), c.z() + std::cos( a ) * r );
				if ( i > 0 )
				{
					dd->draw_line( prev_s, p, sm_col );
				}
				prev_s = p;
			}
		}
	}

	// navmesh のポリゴン辺（緑）＝敵が歩ける領域
	{
		const core::Vector nav_col( 0.2f, 0.85f, 0.35f );
		for ( std::size_t i = 0; shows_ai && i + 1 < nav_edges_.size(); i += 2 )
		{
			dd->draw_line( nav_edges_[ i ], nav_edges_[ i + 1 ], nav_col );
		}
	}

	// オフメッシュ接続（水色）＝地上↔屋上の橋渡し。敵はここを 3D で渡って登る。
	if ( shows_ai )
	{
		const core::Vector link_col( 0.2f, 0.8f, 1.0f );
		for ( const auto& lk : nav_links_ )
		{
			const core::Vector a( lk.start.x(), lk.start.y(), lk.start.z() );
			const core::Vector b( lk.end.x(),   lk.end.y(),   lk.end.z() );
			dd->draw_line( a, b, link_col );
			dd->draw_line( a, a + core::Vector( 0, 0.5f, 0 ), link_col );  // 端点マーカ
			dd->draw_line( b, b + core::Vector( 0, 0.5f, 0 ), link_col );
		}
	}

	// 被弾トレーサー（赤）＝いま撃ってくる敵の目 → プレイヤーの胸。
	// ＋発砲元の頭上に赤い縦線＋×マーカ（一人称でレーザーが見えづらいので発砲元を目立たせる）。
	if ( shows_ai )
	{
		// 視線の高さだと一人称で見えづらいので、足元へ向けて撃つ（斜め下から入ってくる）。
		const Vector pfeet = player_transform_->transform.get_position() + Vector( 0.f, 0.15f, 0.f );
		const core::Vector shot_col( 1.0f, 0.15f, 0.1f );
		for ( const auto& eye : combat_tracers_ )
		{
			const core::Vector e( eye.x(), eye.y(), eye.z() );
			dd->draw_line( e, core::Vector( pfeet.x(), pfeet.y(), pfeet.z() ), shot_col );

			// 発砲元マーカ: 頭上に高い赤い縦線＋大きな×（遠くからでも発砲元が分かる）
			const core::Vector top = e + core::Vector( 0.f, 2.5f, 0.f );
			dd->draw_line( e, top, shot_col );
			dd->draw_line( top + core::Vector( -0.5f, 0.f, -0.5f ), top + core::Vector( 0.5f, 0.f, 0.5f ), shot_col );
			dd->draw_line( top + core::Vector( -0.5f, 0.f,  0.5f ), top + core::Vector( 0.5f, 0.f, -0.5f ), shot_col );
		}
	}

}

void EnemyAiTestScene::render()
{
	// 描く System（RenderSystem など）を、画面のクリアの後に動かす
	get_entity_manager()->render();

	get_graphics_manager()->render_debug_bullet();

	std::stringstream ss;
	ss << "Enemy AI Test  FPS: " << get_main_loop()->get_last_fps() << "\n";
	if ( cleared_ )
	{
		ss << "*** GAME CLEAR! 30 collected in a row ***\n";
	}
	else
	{
		ss << "SCORE: " << score_ << " / 30   (get the spinning yellow cube; caught = reset)\n";
	}
	ss << "HP: " << static_cast< int >( player_hp_ ) << " / " << static_cast< int >( player_hp_max_ );
	if ( hit_flash_ > 0.f ) { ss << "   <<< UNDER FIRE! >>>"; }
	ss << "\n";
	if ( caught_flash_ > 0.f )
	{
		ss << "*** DOWN! streak reset, sent back to start ***\n";
	}
	ss << "WASD move, C: run, Space: jump / hold in air to fly, RMB: umbrella (hold while falling),\n"
	   << "Q: firework, E: smoke, Z: neutralize/carry.\n";
	if ( fps_player_ )
	{
		ss << "jet fuel: " << static_cast< int >( fps_player_->fly_fuel * 100.f ) << "%"
		   << "   umbrella: " << umbrella_count_ << " / " << umbrella_max_
		   << ( fps_player_->umbrella_open ? " [OPEN]" : "" )
		   << "   fall: " << static_cast< int >( fps_player_->fall_speed ) << " m/s"
		   << ( fps_player_->fall_speed > fall_safe_speed_ ? " (!)" : "" )
		   << "\n";
	}
	if ( carried_ )
	{
		ss << "*** carrying a body (Z to drop) ***\n";
	}

	if ( auto* pv = player_->get_component< blue_sky::ecs::PerceivableComponent >() )
	{
		ss << "player noise: " << ( pv->emitting_noise ? "ON (running)" : "off" ) << "\n";
	}

	for ( std::size_t i = 0; i < enemies_.size(); ++i )
	{
		auto* alert = enemies_[ i ]->get_component< blue_sky::ecs::AlertComponent >();
		auto* perc  = enemies_[ i ]->get_component< blue_sky::ecs::PerceptionComponent >();
		if ( ! alert ) { continue; }
		if ( perc && perc->downed )
		{
			ss << "enemy[" << i << "] DOWNED\n";
			continue;
		}
		ss << "enemy[" << i << "]" << ( enemy_kinds_[ i ] == EnemyKind::AntiAir ? "(AA)" : "    " )
		   << " " << state_name( alert->state )
		   << "  awareness=" << alert->awareness << "\n";
	}

	if ( stage_kind_ == StageKind::Chase )
	{
		core::graphics::TextStyle style;
		style.text_color = Color::White;
		style.font_size = 32.f;
		draws_over_.clear();
		draws_over_.reserve( 16 );
		for ( std::size_t i = 0; i < chase_enemies_.size(); ++i ) { draw_chase_lamps( i ); draw_chase_bullet( i ); }
		draw_focus_glow();
		draw_hiding_view();
		binocular_view::draw( binoculars_ );
		draw_chase_item_panel();
		draw_over( [this, style] { get_graphics_manager()->draw_text( 190.f, 16.f, 1900.f, 120.f, get_chase_text().c_str(), style ); } );

		style.font_size = 22.f;
		draw_over( [this, style] { get_graphics_manager()->draw_text( 20.f, 1036.f, 1900.f, 1070.f,
			"WASD : 歩く　左 Shift : 走る（足音が響く）　Space : 跳ぶ　左 Ctrl : しゃがむ／立つ　Q・E : 覗く　　ホイール（1〜5 キー） : 道具を選ぶ　左クリック : 道具を使う　右クリック : 物に働きかける", style ); } );
		draw_run_end();
	}
	else
	{
		get_graphics_manager()->draw_text( 10.f, 10.f, 480.f, 200.f, ss.str().c_str(), Color::White );
	}

	// 画面全体の赤フラッシュ: 被弾・やられ・低HP。imgui の前面描画リストに直接乗せる。
	{
		float a = 0.f;
		if ( hit_flash_    > 0.f ) { a = ( std::max )( a, ( hit_flash_    / 0.35f ) * 0.35f ); } // 被弾
		if ( fall_flash_   > 0.f ) { a = ( std::max )( a, ( fall_flash_   / 0.5f  ) * 0.45f ); } // 落下ダメージ
		if ( caught_flash_ > 0.f && stage_kind_ == StageKind::Chase ) { a = ( std::max )( a, ( std::max )( 0.f, caught_flash_ - 4.f ) * 0.55f ); }
		else if ( caught_flash_ > 0.f ) { a = ( std::max )( a, ( caught_flash_ / 2.0f  ) * 0.55f ); } // やられ
		if ( player_hp_ < 30.f )   { a = ( std::max )( a, ( 1.f - player_hp_ / 30.f ) * 0.22f ); } // 低HPの赤ふち
		if ( a > 0.002f )
		{
			const ImVec2 sz = ImGui::GetIO().DisplaySize;
			ImGui::GetForegroundDrawList()->AddRectFilled(
				ImVec2( 0.f, 0.f ), sz,
				IM_COL32( 200, 20, 20, static_cast< int >( ( std::min )( a, 1.f ) * 255.f ) ) );
		}
	}

	// 被弾フィードバック: 一人称では敵→自分のワールド線はカメラに収束して見えないので、
	// 発砲元をスクリーンへ投影し「敵の画面上位置 → 照準」へ太い赤ビーム＋発砲フラッシュを描く。
	// 敵が画面外なら画面端の赤い矢印で方向を示す。
	if ( fps_player_ && ! combat_tracers_.empty() && stage_kind_ != StageKind::Chase )
	{
		const Vector  ppos = player_transform_->transform.get_position();
		const float   yaw  = fps_player_->yaw;
		const ImVec2  sz   = ImGui::GetIO().DisplaySize;
		const ImVec2  ctr( sz.x * 0.5f, sz.y * 0.5f );
		auto*         dl   = ImGui::GetForegroundDrawList();

		// 描画に使っている view/projection を再利用（Vector*Matrix の2段で変換）
		const auto& fd = get_graphics_manager()->get_frame_render_data()->data();
		auto to_screen = [&]( const Vector& w, ImVec2& out ) -> bool
		{
			const Vector c = ( Vector( w.x(), w.y(), w.z(), 1.f ) * fd.view ) * fd.projection;
			const float wv = c.w();
			if ( wv <= 0.0001f ) return false;                 // カメラ後方
			const float nx = c.x() / wv, ny = c.y() / wv;      // NDC (-1..1)
			out = ImVec2( ( nx * 0.5f + 0.5f ) * sz.x, ( 1.f - ( ny * 0.5f + 0.5f ) ) * sz.y );
			return true;
		};

		// 被弾直後はパルスで太く・大きく（気づきやすさ）
		const float pulse = 1.f + 0.7f * ( hit_flash_ > 0.f ? hit_flash_ / 0.35f : 0.f );

		for ( const auto& s : combat_tracers_ )
		{
			ImVec2 muzzle;
			const bool proj  = to_screen( s, muzzle );
			const bool onscr = proj && muzzle.x > -60.f && muzzle.x < sz.x + 60.f
			                        && muzzle.y > -60.f && muzzle.y < sz.y + 60.f;
			if ( onscr )
			{
				// 発砲元 → 照準 の太い赤ビーム（黒フチ→赤芯）＋発砲フラッシュ
				dl->AddLine( muzzle, ctr, IM_COL32(   0,  0,  0, 190 ), 10.f * pulse );
				dl->AddLine( muzzle, ctr, IM_COL32( 255, 40, 30, 235 ),  5.f * pulse );
				dl->AddCircleFilled( muzzle, 11.f * pulse, IM_COL32( 255,  70, 35, 255 ) );
				dl->AddCircleFilled( muzzle,  5.f * pulse, IM_COL32( 255, 235,190, 255 ) );
			}
			else
			{
				// 画面外の敵: 画面端に大きな赤い矢印で方向を示す
				Vector d = s - ppos;
				const float ang = std::atan2( d.x(), d.z() ) - yaw;   // 前方=0, 右=+
				const float ox = std::sin( ang ), oy = -std::cos( ang );
				const float pxp = -oy, pyp = ox;
				const float R = ( std::min )( sz.x, sz.y ) * 0.42f;
				const float len = 46.f * pulse, wid = 30.f * pulse;
				const ImVec2 tip ( ctr.x + ox * ( R + len ), ctr.y + oy * ( R + len ) );
				const ImVec2 b1  ( ctr.x + ox * R + pxp * wid, ctr.y + oy * R + pyp * wid );
				const ImVec2 b2  ( ctr.x + ox * R - pxp * wid, ctr.y + oy * R - pyp * wid );
				const ImVec2 tipO( ctr.x + ox * ( R + len + 6.f ), ctr.y + oy * ( R + len + 6.f ) );
				const ImVec2 b1O ( ctr.x + ox * ( R - 6.f ) + pxp * ( wid + 6.f ), ctr.y + oy * ( R - 6.f ) + pyp * ( wid + 6.f ) );
				const ImVec2 b2O ( ctr.x + ox * ( R - 6.f ) - pxp * ( wid + 6.f ), ctr.y + oy * ( R - 6.f ) - pyp * ( wid + 6.f ) );
				dl->AddTriangleFilled( tipO, b1O, b2O, IM_COL32(   0,  0,  0, 220 ) );
				dl->AddTriangleFilled( tip,  b1,  b2,  IM_COL32( 255, 40, 30, 255 ) );
			}
		}
	}

	// 傘オーバーレイ: 開いている間、画面上部から吊り下がる和傘の内側を描く。
	// 一人称では傘は視界の外（頭上）にあって見えないので、HUD 文字だけでは効果が分かりにくい。
	// 画面上部を覆う「傘の下から見上げた内側」を描いて、落下が緩んでいることを体で伝える。
	if ( fps_player_ && fps_player_->umbrella_open )
	{
		const ImVec2 sz = ImGui::GetIO().DisplaySize;
		auto*        dl = ImGui::GetForegroundDrawList();

		const float cx   = sz.x * 0.5f;
		const float hubY = sz.y * 0.02f;   // 中棒の先（頂点＝一番近い）
		const float half = sz.x * 0.52f;   // 画面幅より少し広く張り出す
		const float sag  = sz.y * 0.30f;   // 縁の垂れ下がり

		constexpr int K = 10;
		ImVec2 hem[ K + 1 ];
		for ( int i = 0; i <= K; ++i )
		{
			const float f  = static_cast< float >( i ) / K - 0.5f;  // -0.5..0.5
			const float y  = hubY + sag * ( 4.f * f * f );          // 放物線: 中央が高く縁が垂れる
			hem[ i ] = ImVec2( cx + f * 2.f * half, y );
		}

		const ImVec2 hub( cx, hubY );
		const ImU32  panel_a = IM_COL32( 198,  66,  52, 224 );  // 和傘の朱
		const ImU32  panel_b = IM_COL32( 226, 120,  96, 224 );  // 明るい朱（コマの交互）
		const ImU32  rib     = IM_COL32(  74,  26,  22, 235 );  // 骨・縁（濃い焦茶）

		// 扇形パネル（交互色）＝傘のコマ
		for ( int i = 0; i < K; ++i )
		{
			dl->AddTriangleFilled( hub, hem[ i ], hem[ i + 1 ], ( i & 1 ) ? panel_b : panel_a );
		}
		// スカラップ（縁の下向きの膨らみ）＝和傘のフチのなみなみ
		for ( int i = 0; i < K; ++i )
		{
			const ImVec2 mid( ( hem[ i ].x + hem[ i + 1 ].x ) * 0.5f,
			                  ( hem[ i ].y + hem[ i + 1 ].y ) * 0.5f + sz.y * 0.03f );
			dl->AddTriangleFilled( hem[ i ], hem[ i + 1 ], mid, ( i & 1 ) ? panel_a : panel_b );
		}
		// 骨（ハブ→縁の放射線）と縁のライン
		for ( int i = 0; i <= K; ++i )
		{
			dl->AddLine( hub, hem[ i ], rib, 2.f );
		}
		dl->AddPolyline( hem, K + 1, rib, 0, 2.5f );
		dl->AddCircleFilled( hub, 5.f, rib );  // 中棒の先端（石突）
	}

	// 追いかけっこでは調整の窓を出さない（画面の文に重なる。敵は 1 体なので警報の伝播も関係ない）
	if ( stage_kind_ == StageKind::Chase )
	{
		return;
	}

	// 警報伝播の切替（簡単に ON/OFF できるように）
	ImGui::Begin( "Enemy AI" );
	ImGui::Checkbox( "alarm propagation", & alarm_propagation_ );
	ImGui::SliderFloat( "propagation radius", & alarm_radius_, 2.f, 30.f );
	for ( auto* e : enemies_ ) { e->get_component< blue_sky::ecs::AlertComponent >()->alarm_radius = alarm_propagation_ ? alarm_radius_ : 0.f; }

	// 3D サウンド確認: ON で今の位置にループ音のビーコンを固定。離れて左右に回ると
	// 左右のパンと距離減衰が体感できる（正面固定のワンショットでは分かりづらいため）。
	if ( ImGui::Checkbox( "3D sound beacon (loop) @ me", & beacon_on_ ) )
	{
		if ( auto* s = resolve( get_sound_manager()->get_sound_handle( "beacon" ), "beacon" ) )
		{
			if ( beacon_on_ )
			{
				beacon_pos_ = player_transform_->transform.get_position();
				s->set_3d_position( beacon_pos_.x(), beacon_pos_.y(), beacon_pos_.z() );
				s->play( true );   // ループ
			}
			else
			{
				s->stop();
			}
		}
	}
	if ( beacon_on_ )
	{
		ImGui::Text( "beacon @ (%.1f, %.1f, %.1f)  dist=%.1f m",
			beacon_pos_.x(), beacon_pos_.y(), beacon_pos_.z(),
			( beacon_pos_ - player_transform_->transform.get_position() ).length() );
	}
	ImGui::End();
}

} // namespace blue_sky
