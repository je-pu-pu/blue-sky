#include "MusicGamePrototypeScene.h"
#include <blue_sky/Fader.h>

#include <blue_sky/SceneManager.h>
#include <blue_sky/GameMain.h>
#include <blue_sky/graphics/GraphicsManager.h>
#include <blue_sky/graphics/shader/LitShader.h>
#include <blue_sky/Input.h>

#include <core/ecs/component/TransformComponent.h>
#include <core/ecs/component/CameraComponent.h>
#include <core/ecs/component/ModelComponent.h>
#include <core/ecs/component/RigidBodyComponent.h>
#include <core/ecs/component/RenderComponent.h>
#include <blue_sky/ecs/component/FpsPlayerComponent.h>
#include <blue_sky/ecs/component/BalloonComponent.h>

#include <core/ecs/system/RenderSystem.h>
#include <core/ecs/system/PhysicsSystem.h>
#include <blue_sky/ecs/system/FpsPlayerControlSystem.h>
#include <blue_sky/ecs/system/BalloonSystem.h>

#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <core/sound/SoundManager.h>
#include <core/sound/SoundEngine.h>
#include <core/sound/MidiSequencer.h>

#include <common/random.h>

#include <game/MainLoop.h>

#include <algorithm>
#include <vector>
#include <sstream>

namespace blue_sky
{

using RigidBodyShapeType = core::physics::RigidBodyShapeType;

MusicGamePrototypeScene::MusicGamePrototypeScene( GameMain& game_main )
	: Scene( game_main )
	, player_( get_entity_manager()->create_entity() )
{
	get_graphics_manager()->load_paper_textures();

	// 物理のデバッグ表示は GameMain が物理の世界に渡してある（物理の世界は 1 つで、作り直さない）

	// System を追加する (順序が重要)
	get_entity_manager()->add_system< core::ecs::PhysicsSystem >( 0, get_physics_manager() );
	get_entity_manager()->add_system< blue_sky::ecs::FpsPlayerControlSystem >( 10, get_input(), get_physics_manager() );
	get_entity_manager()->add_system< blue_sky::ecs::BalloonSystem >( 20, get_physics_manager() );
	get_entity_manager()->add_system< core::ecs::RenderSystem >( core::ecs::RENDER_PRIORITY, get_graphics_manager(), get_time_manager() );

	// プレイヤーを設定 (ビルの屋上に配置)
	player_transform_ = player_->add_component< core::ecs::TransformComponent >();
	player_transform_->transform.set_identity();
	player_transform_->transform.set_position( Vector( 0.f, 102.f, 0.f ) );

	// FPS プレイヤーコンポーネント
	fps_player_ = player_->add_component< blue_sky::ecs::FpsPlayerComponent >();
	fps_player_->move_speed = 5.f;
	fps_player_->eye_height = 0.8f;
	fps_player_->jump_impulse = 350.f; // 70kg × 5m/s = 350 N·s

	// RigidBody (Capsule 形状)
	auto* rigid_body = player_->add_component< core::ecs::RigidBodyComponent >();
	rigid_body->shape_type = RigidBodyShapeType::Capsule;
	rigid_body->shape_size = Vector( 0.3f, 1.0f, 0.f ); // radius=0.3, height=1.0
	rigid_body->offset = Vector( 0.f, 0.8f, 0.f );       // 足元を原点に
	rigid_body->mass = 70.f;                              // 70kg
	rigid_body->angular_factor = Vector( 0.f, 0.f, 0.f ); // 転倒防止
	rigid_body->friction = 0.1f;
	rigid_body->collision_group = core::physics::CollisionGroup::Player;
	rigid_body->collision_mask = core::physics::CollisionGroup::All;

	// カメラコンポーネント
	player_camera_ = player_->add_component< core::ecs::CameraComponent >();
	player_camera_->eye_offset = Vector( 0.f, 1.5f, 0.f ); // 目の高さ (足元から 1.5m)

	get_graphics_manager()->set_main_camera_info( player_transform_, player_camera_ );

	// 地面を配置
	{
		auto* e = get_entity_manager()->create_entity();
		auto* t = e->add_component< core::ecs::TransformComponent >();
		t->transform.set_identity();
		e->add_component< core::ecs::RenderComponent >();
		auto* m = e->add_component< core::ecs::ModelComponent>();
		m->model = get_graphics_manager()->get_model_handle( get_graphics_manager()->load_model( "ground" ) );

		// 地面の RigidBody (静的)
		auto* ground_rigid_body = e->add_component< core::ecs::RigidBodyComponent >();
		ground_rigid_body->shape_type = RigidBodyShapeType::Box;
		ground_rigid_body->shape_size = Vector( 500.f, 1.f, 500.f ); // 大きな平面
		ground_rigid_body->offset = Vector( 0.f, -1.f, 0.f );        // 地表が Y=0
		ground_rigid_body->mass = 0.f;
	}

	Model* models[ 2 ] = {
		get_graphics_manager()->load_model( "building-red" ),
		get_graphics_manager()->load_model( "building-white" ),
	};

	// シェーダーを設定 ( flat から lit に変更 )。モデルはこのシーン専用で、GraphicsManager が持ち続ける
	// すでに lit にしたもの（このシーンに入り直したとき）はそのまま使う（以前は入るたびに複製を作り、古い複製が溜まっていた）
	for ( auto* m : models )
	{
		for ( size_t n = 0; n < m->get_shader_count(); n++ )
		{
			if ( dynamic_cast< const graphics::shader::LitShader* >( m->get_shader_at( n ) ) )
			{
				continue;
			}

			auto* shader = get_graphics_manager()->clone_shader( get_graphics_manager()->get_shader( "lit" ) );
			shader->set_texture_at( 0, m->get_shader_at( n )->get_texture_at( 0 ) );

			m->set_shader_at( n, shader );
		}
	}

	// 建物をランダムに配置 (屋上の位置を記録)
	struct BuildingInfo { float x, y, z, rooftop_y; bool exists; };
	std::vector< std::vector< BuildingInfo > > buildings( 30, std::vector< BuildingInfo >( 10 ) );

	for ( int z = 0; z < 30; z++ )
	{
		for ( int x = 0; x < 10; x++ )
		{
			// (0, 0) はプレイヤーの初期位置なので確実に配置
			const bool is_spawn_point = ( x == 0 && z == 0 );

			if ( ! is_spawn_point && common::random( 0, 1 ) == 0 )
			{
				buildings[ z ][ x ].exists = false;
				continue;
			}

			auto* e = get_entity_manager()->create_entity();
			auto* t = e->add_component< core::ecs::TransformComponent >();
			t->transform.set_identity();

			// スポーン地点のビルは最大高さ (Y=0) に固定
			float building_y = is_spawn_point ? 0.f : common::random( -8, 0 ) * 10.f;
			float world_x = x * 12.f;
			float world_z = z * 12.f;
			t->transform.set_position( Vector( world_x, building_y, world_z ) );

			// ビル情報を記録 (屋上 = building_y + 100)
			buildings[ z ][ x ] = { world_x, building_y, world_z, building_y + 100.f, true };

			e->add_component< core::ecs::RenderComponent >();
			auto* m = e->add_component< core::ecs::ModelComponent>();
			m->model = get_graphics_manager()->get_model_handle( models[ common::random( 0, 1 ) ] );

			auto* building_rigid_body = e->add_component< core::ecs::RigidBodyComponent >();
			building_rigid_body->shape_type = RigidBodyShapeType::Box;
			building_rigid_body->shape_size = Vector( 5.f, 50.f, 5.f );
			building_rigid_body->offset = Vector( 0.f, 50.f, 0.f );
			building_rigid_body->mass = 0.f; // 静的オブジェクト
		}
	}

	// 風船モデルを読み込み
	const auto balloon_model = get_graphics_manager()->get_model_handle( get_graphics_manager()->load_model( "balloon" ) );

	// 2 つのビルの屋上の間に、風船を 3 つ並べる
	auto connect = [&] ( const auto& b1, const auto& b2 )
	{
		const float y = ( b1.rooftop_y + b2.rooftop_y ) / 2.f + 5.f; // 屋上より少し上

		for ( int i = 1; i <= 3; i++ )
		{
			const float t = static_cast< float >( i ) / 4.f;

			auto* balloon = get_entity_manager()->create_entity();
			auto* transform = balloon->add_component< core::ecs::TransformComponent >();
			transform->transform.set_identity();
			transform->transform.set_position( Vector( b1.x + ( b2.x - b1.x ) * t, y, b1.z + ( b2.z - b1.z ) * t ) );

			balloon->add_component< core::ecs::RenderComponent >();
			balloon->add_component< core::ecs::ModelComponent >()->model = balloon_model;
			balloon->add_component< blue_sky::ecs::BalloonComponent >()->lift_force = 400.f;

			// 風船の RigidBody (静的な球)
			auto* body = balloon->add_component< core::ecs::RigidBodyComponent >();
			body->shape_type = RigidBodyShapeType::Sphere;
			body->shape_size = Vector( 1.5f, 0.f, 0.f ); // 半径 1.5m
			body->mass = 0.f; // 静的オブジェクト
			body->collision_group = core::physics::CollisionGroup::Balloon;
			body->collision_mask = core::physics::CollisionGroup::Player; // プレイヤーとのみ衝突
		}
	};

	// 隣接するビル間に風船の連なりを配置
	for ( int z = 0; z < 30; z++ )
	{
		for ( int x = 0; x < 10; x++ )
		{
			if ( ! buildings[ z ][ x ].exists ) continue;

			const auto& b1 = buildings[ z ][ x ];

			// 隣（X方向・Z方向）のビルと風船でつなぐ
			if ( x + 1 < 10 && buildings[ z ][ x + 1 ].exists ) { connect( b1, buildings[ z ][ x + 1 ] ); }
			if ( z + 1 < 30 && buildings[ z + 1 ][ x ].exists ) { connect( b1, buildings[ z + 1 ][ x ] ); }
		}
	}

	// MIDI シーケンサーを初期化
	midi_sequencer_ = std::make_unique< core::sound::MidiSequencer >(
		"media/music/gun.mid",
		get_sound_manager()->get_sound_engine()->get_midi_synthesizer()
	);
}

void MusicGamePrototypeScene::update()
{
	Scene::update();

	if ( get_input()->push( Input::Button::A ) )
	{
		// 落下する球を作成
		auto* e = get_entity_manager()->create_entity();
		auto* t = e->add_component< core::ecs::TransformComponent >();
		t->transform.set_identity();
		t->transform.set_position( player_transform_->transform.get_position() + Vector( 0.f, 0.5f, 0.f ) );

		e->add_component< core::ecs::RenderComponent >();
		auto* m = e->add_component< core::ecs::ModelComponent >();
		m->model = get_graphics_manager()->get_model_handle( get_graphics_manager()->load_model( "box-1x1x1" ) );

		auto* rigid_body = e->add_component< core::ecs::RigidBodyComponent >();
		rigid_body->shape_type = RigidBodyShapeType::Box;
		rigid_body->shape_size = Vector( 0.5f, 0.5f, 0.5f );
		rigid_body->offset = Vector( 0.f, 0.5f, 0.f );
		rigid_body->mass = 1.f; // 動的オブジェクト
	}

	get_fader()->update();	// Lua の start_fade_in・start_fade_out で決めたフェードを進める（以前は GraphicsManager::update）
	get_graphics_manager()->clear_debug_bullet();

	get_entity_manager()->update();

	// MIDI シーケンサーを処理
	midi_sequencer_->process();

	// ビート進行度を計算 (1.0 → 0.0)
	// get_ticks() は現在のビート内での経過 ticks を返す
	float beat_progress = 0.f;
	const float ticks_per_beat = midi_sequencer_->get_ticks_per_beat();
	if ( ticks_per_beat > 0.f )
	{
		beat_progress = 1.f - static_cast< float >( midi_sequencer_->get_ticks() ) / ticks_per_beat;
		beat_progress = std::clamp( beat_progress, 0.f, 1.f );
	}
	get_graphics_manager()->get_frame_render_data()->data().beat_progress = beat_progress;
}

void MusicGamePrototypeScene::render()
{
	// 描く System（RenderSystem など）を、画面のクリアの後に動かす
	get_entity_manager()->render();

	// デバッグ描画を行う
	get_graphics_manager()->render_debug_bullet();

	// FPS / ドローコール数 表示
	std::stringstream ss;
	ss << "FPS: " << get_game_main()->get_main_loop()->get_last_fps() << "\n";
	ss << "Draw: " << get_graphics_manager()->get_draw_count();

	get_graphics_manager()->draw_text( 10.f, 10.f, 200.f, 150.f, ss.str().c_str(), Color::White );
}

} // namespace blue_sky
