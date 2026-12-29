#include "ChaseScene.h"
#include "ChaseHideoutInterior.h"
#include "ChaseStageLayoutLarge.h"
#include "NavMeshBoxes.h"

#include <blue_sky/Fader.h>
#include <blue_sky/Input.h>
#include <blue_sky/graphics/GraphicsManager.h>
#include <blue_sky/graphics/StyleLab.h>
#include <blue_sky/GameMain.h>

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/chase/Floor.h>
#include <blue_sky/ecs/chase/RobotLook.h>
#include <blue_sky/ecs/component/SmokeComponent.h>
#include <blue_sky/ecs/component/SoundComponent.h>
#include <blue_sky/ecs/component/StyleForegroundComponent.h>
#include <blue_sky/ecs/component/chase/GlowComponent.h>
#include <blue_sky/ecs/system/AlarmPropagationSystem.h>
#include <blue_sky/ecs/system/AlertSystem.h>
#include <blue_sky/ecs/system/FpsPlayerControlSystem.h>
#include <blue_sky/ecs/system/ParticleEffectRenderSystem.h>
#include <blue_sky/ecs/system/ParticleEffectSystem.h>
#include <blue_sky/ecs/system/PatrolSystem.h>
#include <blue_sky/ecs/system/PerceptionSystem.h>
#include <blue_sky/ecs/component/HaloComponent.h>
#include <blue_sky/ecs/system/HaloRenderSystem.h>
#include <blue_sky/ecs/system/SoundSystem.h>
#include <blue_sky/ecs/system/StyleRenderSystem.h>
#include <blue_sky/ecs/system/chase/BinocularsSystem.h>
#include <blue_sky/ecs/system/chase/CatchSystem.h>
#include <blue_sky/ecs/system/chase/ChaseHudSystem.h>
#include <blue_sky/ecs/system/chase/ChaseInputSystem.h>
#include <blue_sky/ecs/system/chase/ChasePhase.h>
#include <blue_sky/ecs/system/chase/ChaseRunSystem.h>
#include <blue_sky/ecs/system/chase/EnemyFootingSystem.h>
#include <blue_sky/ecs/system/chase/EnemyFootstepSystem.h>
#include <blue_sky/ecs/system/chase/EnemyPursuitSystem.h>
#include <blue_sky/ecs/system/chase/EnemySearchSystem.h>
#include <blue_sky/ecs/system/chase/EnemySenseSystem.h>
#include <blue_sky/ecs/system/chase/EnemyMotorSystem.h>
#include <blue_sky/ecs/system/chase/EnemyVoiceSystem.h>
#include <blue_sky/ecs/system/chase/EscapeSystem.h>
#include <blue_sky/ecs/system/chase/FallDamageSystem.h>
#include <blue_sky/ecs/system/chase/FallViewSystem.h>
#include <blue_sky/ecs/system/chase/FocusGlowSystem.h>
#include <blue_sky/ecs/system/chase/FocusOutlineSystem.h>
#include <blue_sky/ecs/system/chase/FocusSystem.h>
#include <blue_sky/ecs/system/chase/GateSystem.h>
#include <blue_sky/ecs/system/chase/GunSystem.h>
#include <blue_sky/ecs/system/chase/HealthSystem.h>
#include <blue_sky/ecs/system/chase/HealthTimerSystem.h>
#include <blue_sky/ecs/system/chase/HidingSystem.h>
#include <blue_sky/ecs/system/chase/InteractSystem.h>
#include <blue_sky/ecs/system/chase/PlayerNoiseSystem.h>
#include <blue_sky/ecs/system/chase/PlayerSpeedSystem.h>
#include <blue_sky/ecs/system/chase/PlayerViewSystem.h>
#include <blue_sky/ecs/system/chase/PostureSystem.h>
#include <blue_sky/ecs/system/chase/RobotBodySystem.h>
#include <blue_sky/ecs/system/chase/RobotLightSystem.h>
#include <blue_sky/ecs/system/chase/SentrySystem.h>
#include <blue_sky/ecs/system/chase/TrailRenderSystem.h>
#include <blue_sky/ecs/system/chase/TrailSystem.h>
#include <blue_sky/ecs/system/chase/SoundMuffleSystem.h>
#include <blue_sky/ecs/system/chase/StageVisualSystem.h>
#include <blue_sky/ecs/system/chase/SwaySystem.h>
#include <blue_sky/ecs/system/chase/ToolSystem.h>
#include <blue_sky/ecs/system/chase/TrapSystem.h>

#include <core/ecs/Entity.h>
#include <blue_sky/ecs/component/chase/BalanceComponent.h>
#include <blue_sky/ecs/component/chase/DebrisComponent.h>
#include <blue_sky/ecs/component/chase/HideoutPartComponent.h>
#include <blue_sky/ecs/component/chase/NoisePropComponent.h>
#include <blue_sky/ecs/component/chase/NoisePropSize.h>
#include <blue_sky/ecs/system/chase/BalanceSystem.h>
#include <blue_sky/ecs/system/chase/ThrowSystem.h>
#include <blue_sky/ecs/system/chase/DebrisSystem.h>
#include <blue_sky/ecs/system/chase/HeldItemSystem.h>
#include <blue_sky/ecs/system/chase/ThrowAimSystem.h>
#include <blue_sky/ecs/system/chase/ThrownItemSystem.h>
#include <blue_sky/ecs/component/chase/ThrowAimComponent.h>
#include <blue_sky/ecs/component/chase/HeldItemComponent.h>
#include <blue_sky/ecs/component/chase/ToolPickupComponent.h>
#include <blue_sky/ecs/component/chase/BellComponent.h>
#include <blue_sky/ecs/component/chase/ClimbComponent.h>
#include <blue_sky/ecs/component/chase/RideComponent.h>
#include <blue_sky/ecs/system/chase/BellRenderSystem.h>
#include <blue_sky/ecs/system/chase/BellSystem.h>
#include <blue_sky/ecs/system/chase/ItemPoweredSystem.h>
#include <blue_sky/ecs/system/chase/BellViewSystem.h>
#include <blue_sky/ecs/system/chase/ClimbSystem.h>
#include <blue_sky/ecs/system/chase/ZiplineSystem.h>
#include <blue_sky/ecs/component/chase/ThrownItemComponent.h>
#include <blue_sky/ecs/system/chase/HideoutViewSystem.h>
#include <blue_sky/ecs/system/chase/NoisePropSystem.h>
#include <blue_sky/ecs/system/chase/ReplaySystem.h>
#include <core/ecs/EntityManager.h>
#include <core/ecs/component/ModelComponent.h>
#include <core/ecs/component/RenderComponent.h>
#include <core/ecs/system/PhysicsSystem.h>
#include <core/ecs/system/RenderSystem.h>
#include <core/graphics/DebugDraw.h>
#include <core/math/Quaternion.h>
#include <core/sound/Sound.h>
#include <core/sound/SoundManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky
{

using core::ecs::CameraComponent;
using core::ecs::EntityId;
using core::ecs::ModelComponent;
using core::ecs::RenderComponent;
using core::ecs::RigidBodyComponent;
using core::ecs::TransformComponent;
using core::math::Vector;
using core::physics::RigidBodyShapeType;

namespace
{

constexpr bool  uses_jet = false;				///< ジェットを使うか（最終的に入れるか未定なので、いったん切っている。true で戻る）
constexpr float jump_impulse = 70.f * 3.43f;	///< 跳ぶ力 : 体重 70kg で 0.6m（chase_stage::jump_height）
const Vector underground( 0.f, -1000.f, 0.f );	///< 使わないときに置いておく所

Vector to_vector( const chase_stage::Point& p ) { return Vector( p.x, p.y, p.z ); }

EntityId get_id( const core::ecs::Entity* entity ) { return static_cast< EntityId >( entity->get_id() ); }

TransformComponent* add_transform( core::ecs::Entity* entity, const Vector& position )
{
	auto* t = entity->add_component< TransformComponent >();
	t->transform.set_identity();
	t->transform.set_position( position );
	return t;
}

/// 動かない箱の当たり
void add_static_body( core::ecs::Entity* entity, const Vector& half, const Vector& offset )
{
	auto* rb = entity->add_component< RigidBodyComponent >();
	rb->shape_type = RigidBodyShapeType::Box;
	rb->shape_size = half;
	rb->offset = offset;
	rb->mass = 0.f;
}

/// 箱の見た目の、模様（横の面・上の面）、模様 1 枚の大きさ (m)、貼り方（0 : 世界の座標で続ける / 1 : 割り切れる数だけ並べる / 2 : 1 面に 1 枚 / 4 : 室外機）、足元の暗さ、掛ける色
struct Surface { const char* side; const char* top; float tile, fit, grime; core::Color color; };

Surface get_surface( chase_stage::Paint paint, chase_stage::Skin skin )
{
	using chase_stage::Paint;
	using chase_stage::Skin;

	switch ( skin )
	{
	case Skin::Bin:       return { "bin",       "tin",       1.f, 2.f, 0.45f, core::Color::White };
	case Skin::Tin:       return { "tin",       "tin",       1.f, 1.f, 0.30f, core::Color::White };
	case Skin::Cardboard: return { "cardboard", "cardboard", 1.f, 2.f, 0.30f, core::Color( 1.05f, 1.f, 0.95f, 1.f ) };
	case Skin::Car:       return { "car",       "tin",       1.f, 2.f, 0.30f, core::Color::White };
	case Skin::Glass:     return { "glass",     "glass",     1.f, 2.f, 0.00f, core::Color::White };
	case Skin::Rubber:    return { "roof",      "roof",      1.f, 0.f, 0.00f, core::Color( 0.18f, 0.18f, 0.20f, 1.f ) };
	case Skin::Seat:      return { "roof",      "roof",      1.f, 0.f, 0.00f, core::Color( 0.62f, 0.20f, 0.16f, 1.f ) };
	case Skin::Unit:       return { "unit",      "robot-plain", 0.5f, 4.f, 0.15f, core::Color::White };
	case Skin::ClothRed:    return { "cloth", "cloth", 1.0f, 2.f, 0.00f, core::Color( 1.05f, 0.30f, 0.24f, 1.f ) };
	case Skin::ClothWhite:  return { "cloth", "cloth", 1.0f, 2.f, 0.00f, core::Color( 1.15f, 1.20f, 1.30f, 1.f ) };
	case Skin::ClothYellow: return { "cloth", "cloth", 1.0f, 2.f, 0.00f, core::Color( 1.20f, 0.86f, 0.26f, 1.f ) };
	case Skin::Block:     return { "concrete",  "concrete",  1.f, 2.f, 0.40f, core::Color::White };
	case Skin::Metal:     return { "concrete",  "concrete",  1.f, 0.f, 0.00f, core::Color( 0.45f, 0.58f, 0.95f, 1.f ) };
	case Skin::Lamp:      return { "concrete",  "concrete",  1.f, 0.f, 0.00f, core::Color( 1.3f, 1.2f, 0.85f, 1.f ) };
	default: break;
	}

	const bool is_facade = skin == Skin::Facade;
	const char* wall = is_facade ? "facade" : "brick";
	const float tile = is_facade ? chase_stage::window_pitch : 1.5f, fit = is_facade ? 1.f : 0.f;

	switch ( paint )
	{
	case Paint::OuterWall: return { "concrete", "concrete", 3.2f, 0.f, 0.50f, core::Color( 0.86f, 0.85f, 0.82f, 1.f ) };
	case Paint::Center:    return { "plaster",  "roof",     3.0f, 0.f, 0.45f, core::Color( 1.05f, 0.98f, 0.82f, 1.f ) };
	case Paint::NorthEast: return { wall,       "roof",     tile, fit, 0.45f, core::Color( 1.05f, 0.72f, 0.56f, 1.f ) };
	case Paint::SouthEast: return { wall,       "roof",     tile, fit, 0.45f, core::Color( 0.90f, 0.80f, 0.90f, 1.f ) };
	case Paint::SouthWest: return { wall,       "roof",     tile, fit, 0.45f, core::Color( 0.78f, 0.88f, 0.70f, 1.f ) };
	case Paint::NorthWest: return { wall,       "roof",     tile, fit, 0.45f, core::Color( 0.74f, 0.88f, 0.98f, 1.f ) };
	case Paint::Cover:     return { "crate",    "crate",    1.2f, 1.f, 0.35f, core::Color::White };
	case Paint::Tower:     return { "shutter",  "shutter",  2.5f, 0.f, 0.00f, core::Color( 1.15f, 0.22f, 0.16f, 1.f ) };
	case Paint::Gate:      return { "concrete", "tile",     2.0f, 0.f, 0.20f, core::Color( 0.28f, 0.95f, 0.48f, 1.f ) };
	case Paint::GateDoor:  return { "shutter",  "shutter",  2.0f, 0.f, 0.30f, core::Color( 1.00f, 0.22f, 0.50f, 1.f ) };
	case Paint::Doorway:   return { "crate",    "crate",    0.6f, 0.f, 0.20f, core::Color( 1.30f, 0.88f, 0.48f, 1.f ) };
	case Paint::Courtyard: return { "tile",     "tile",     2.4f, 0.f, 0.00f, core::Color( 0.70f, 1.00f, 1.02f, 1.f ) };
	case Paint::StairTread: return { "iron",     "steel",    0.6f, 0.f, 0.00f, core::Color( 1.10f, 1.08f, 1.05f, 1.f ) };
	case Paint::Iron:       return { "iron",     "iron",     0.9f, 0.f, 0.00f, core::Color::White };
	case Paint::Chimney:   return { "brick",    "roof",     1.5f, 0.f, 0.00f, core::Color( 0.85f, 0.45f, 0.36f, 1.f ) };
	default:               return { "concrete", "concrete", 2.0f, 0.f, 0.00f, core::Color::White };
	}
}

/// 100m のステージをファイルから組み立てる。書き間違いは、行の番号と理由をログに出して、その行だけ飛ばす
chase_stage::Layout load_large_layout()
{
	const auto file = chase_stage::load_stage_file( chase_stage::LARGE_STAGE_FILE );
	for ( const auto& w : file.warnings ) { debug_log( "[ChaseStage] " + w ); }
	return chase_stage::make_large_layout( file );
}

} // namespace

ChaseScene::ChaseScene( GameMain& game_main, StageKind kind )
	: Scene( game_main )
	, kind_( kind )
{
	get_graphics_manager()->setup_default_shaders();
	get_graphics_manager()->load_paper_textures();
	get_graphics_manager()->set_sky_box( "sky-box-3" );

	style_lab_ = std::make_unique< graphics::StyleLab >( get_graphics_manager() );
	if ( const auto& style = get_game_main()->get_dev_options().style ) { style_lab_->set_mode_by_name( * style ); }

	const auto layout = kind == StageKind::Large ? load_large_layout() : chase_stage::make_layout();
	enemy_count_ = layout.enemies.size();

	load_sounds();
	add_systems();

	auto* game = get_entity_manager()->create_entity();
	stage_ = game->add_component< ecs::ChaseStageComponent >();
	auto* run = game->add_component< ecs::ChaseRunComponent >();
	run->gate_closed.assign( layout.gate_doors.size(), false );
	run->gate_shift.assign( layout.gate_doors.size(), 0.f );

	stage_->spawn = to_vector( layout.spawn );
	stage_->spawn_yaw = layout.spawn_yaw;
	stage_->spawn_pitch = layout.spawn_pitch;
	stage_->item_position = to_vector( layout.item );
	stage_->item_scale = Vector( 0.5f, 0.5f, 0.5f );
	stage_->traps = layout.traps;
	stage_->hideouts = layout.hideouts;
	stage_->planks = layout.planks;
	stage_->noisy_floors = layout.noisy_floors;
	stage_->stairs = layout.stairs;
	stage_->iron_floors = layout.iron_floors;
	stage_->ziplines = layout.ziplines;
	stage_->beams = layout.beams;
	stage_->escape_half = layout.escape_half;
	stage_->gate_time = layout.gate_time;
	stage_->alarm_radius = layout.alarm_radius;
	stage_->goal = layout.goal;
	for ( const auto& p : layout.lookouts )      { stage_->lookouts.push_back( to_vector( p ) ); }
	for ( const auto& p : layout.roof_lookouts ) { stage_->roof_lookouts.push_back( to_vector( p ) ); }

	create_player( layout );
	create_ground( layout );
	create_tools();
	create_blocks( layout );
	create_gates( layout );
	create_beams( layout );
	create_hideout_interiors( layout );
	create_noise_props( layout );
	create_props( layout );
	create_bells_and_ziplines( layout );
	build_navmesh( layout );

	for ( const auto& plan : layout.enemies ) { create_enemy( plan ); }

	auto found = ecs::chase::find_game( * get_entity_manager() );
	ecs::chase::reset( * get_physics_manager(), * found );
}

ChaseScene::~ChaseScene()
{
	for ( std::size_t i = 0; i < enemy_count_; ++i ) { stop_sound( ( "chasing-" + std::to_string( i ) ).c_str() ); }
	get_graphics_manager()->unset_sky_box();

	// 複製したモデルとシェーダーを解放する（解放はシーンの切り替えの flush_releases）
	for ( auto h : cloned_shaders_ ) { if ( auto* s = get_graphics_manager()->resolve_shader( h ) ) { get_graphics_manager()->destroy_shader( s ); } }
	for ( auto h : cloned_models_ )  { if ( auto* m = get_graphics_manager()->resolve_model( h ) )  { get_graphics_manager()->release_model( m ); } }
}

void ChaseScene::load_sounds()
{
	// 追いかけっこの音は、すべてこのステージのために作ったもの（tools/chase_assets/make_chase_assets.py）
	auto* sm = get_sound_manager();

	// 自分
	for ( const auto kind : ecs::floor_kind::all )    // 足音 : 床の素材 × しゃがむ・歩く・走る × 左右
	{
		for ( const char* step : { "-soft-1", "-soft-2", "-walk-1", "-walk-2", "-run-1", "-run-2" } ) { const string_t sound = string_t( "step-" ) + ecs::floor_kind::get_name( kind ) + step; sm->load( sound.c_str(), ( "chase-" + sound ).c_str() ); }
	}
	sm->load( "creak",       "chase-creak" );       // 板の上を歩いた
	sm->load( "gust",        "chase-gust" );        // 高い渡り道に、横から吹く風
	sm->load( "bell-low",    "chase-bell-low" );    // 鐘の低い響き。向きが無く、どこでも聞こえる
	sm->load( "bell-great-low", "chase-bell-great-low" );
	sm->load( "fall-wind",   "chase-fall-wind" );   // 落ちている間の、耳もとの風
	sm->load( "jump",        "chase-jump" );
	sm->load( "land",        "chase-land" );
	sm->load( "hit",         "chase-hurt" );        // 高い所から落ちて、けがをした
	for ( const char* sound : { "breath-1", "breath-2", "breath-hard-1", "breath-hard-2" } ) { sm->load( sound, ( string_t( "chase-" ) + sound ).c_str() ); }    // 走って息が上がった・息が切れた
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
	for ( const char* sound : { "binoculars-up", "binoculars-down", "binoculars-zoom" } ) { sm->load( sound, ( string_t( "chase-" ) + sound ).c_str() ); }
	sm->load( "can-pick",    "chase-can-pick" );
	sm->load( "can-throw",   "chase-can-throw" );
	for ( const char* sound : { "can-kick", "can-hit", "can-roll", "pot-tip", "pot-break", "bottle-break" } ) { sm->load_3d_sound( sound, ( string_t( "chase-" ) + sound ).c_str() ); }
	for ( const char* sound : { "sling-pull", "sling-shot", "stone-pick", "zipline", "zipline-grab", "rewind", "cloth", "item-pick", "umbrella-close", "climb", "sling-slack" } ) { sm->load( sound, ( string_t( "chase-" ) + sound ).c_str() ); }
	for ( const char* sound : { "stone-hit", "robot-clang", "switch", "bell", "bell-great" } ) { sm->load_3d_sound( sound, ( string_t( "chase-" ) + sound ).c_str() ); }
	sm->load_3d_sound( "firework", "chase-rat-firework" );
	sm->load_3d_sound( "smoke",    "chase-smoke" );

	// 町の仕掛け
	sm->load_3d_sound( "alarm",    "chase-alarm" ); // 警報（気づかれた所・触れた仕掛けの位置）
	sm->load( "gate-close",  "chase-gate-close" );
	sm->load( "gate-open",   "chase-gate-open" );
	sm->load( "hide-locker", "chase-hide-metal" );  // ゴミ箱・車・トタン板の出入り
	sm->load( "hide-boxes",  "chase-hide-boxes" );  // 段ボールの束の出入り

	// ロボット。敵ごとに別の音として読む（同じ名前だと、2 体目が鳴らしたときに 1 体目の音が切れる）
	sm->load_3d_sound( "neutralize", "chase-robot-down" );
	for ( std::size_t i = 0; i < enemy_count_; ++i )
	{
		auto load = [&] ( const char* sound, const string_t& file ) { sm->load_3d_sound( ( string_t( sound ) + "-" + std::to_string( i ) ).c_str(), file.c_str() ); };
		for ( const auto kind : ecs::floor_kind::all )    // 床の素材で変わるので、見えなくても居場所の見当がつく
		{
			for ( const char* foot : { "-1", "-2" } ) { const string_t step = string_t( "step-" ) + ecs::floor_kind::get_name( kind ) + foot; load( step.c_str(), "chase-robot-" + step ); }
		}
		load( "chasing", "chase-robot-run" );       // 追ってきている間、敵の位置から鳴り続ける
		load( "hum",     "chase-robot-hum" );       // 体の動力のうなり。近くにいる間、鳴り続ける
		load( "reach",   "chase-robot-reach" );     // 手が届いて、腕を伸ばす
		load( "aim",     "chase-gun-aim" );         // 構える : 腕が上がるにつれて高くなり、こちらを向ききると「カチッ」
		load( "unaim",   "chase-gun-lost" );        // 狙えなくなった : うなりが下がって、力が抜ける
		load( "shot",    "chase-gun-shot" );
		for ( const char* sound : { "rapid1", "rapid2", "rapid3" } ) { load( sound, "chase-gun-rapid" ); }    // 連射。順に鳴らして、前の弾の響きを切らない

		// 独り言 : 低い声と高い声の 2 種類を、交互に使う
		for ( const char* line : { "calm-1", "calm-2", "what", "where", "comeout", "found", "wait", "escape", "lost", "giveup", "mistake", "stolen", "fallen", "caught" } )
		{
			load( line, string_t( "chase-voice-" ) + ( i % 2 == 0 ? "a-" : "b-" ) + line );
		}
	}

	if ( auto* bgm = sm->load_music( "bgm", "chase-wind" ) ) { bgm->play( true ); }    // 青空の下の風
}

void ChaseScene::add_systems()
{
	namespace phase = ecs::chase_phase;

	auto* manager  = get_entity_manager();
	auto* physics  = get_physics_manager();
	auto* graphics = get_graphics_manager();
	auto* time     = get_time_manager();
	sound_context_.sound_manager = get_sound_manager();

	manager->add_system< ecs::ChaseInputSystem >( phase::INPUT, get_input() );
	manager->add_system< ecs::ToolSystem >( phase::TOOL, time );
	manager->add_system< ecs::ThrowSystem >( phase::THROW, physics, time );
	manager->add_system< ecs::FocusSystem >( phase::FOCUS );
	manager->add_system< ecs::InteractSystem >( phase::INTERACT );
	manager->add_system< ecs::ChaseRunSystem >( phase::RUN, physics, time );
	manager->add_system< ecs::TrapSystem >( phase::TRAP );
	manager->add_system< ecs::PlayerNoiseSystem >( phase::PLAYER_NOISE, physics, time );
	manager->add_system< ecs::ThrownItemSystem >( phase::THROWN_ITEM, physics, time );
	manager->add_system< ecs::TrailSystem >( phase::TRAIL, time );
	manager->add_system< ecs::NoisePropSystem >( phase::NOISE_PROP, physics, time );
	manager->add_system< ecs::ItemPoweredSystem >( phase::ITEM_POWER, time );
	manager->add_system< ecs::BellSystem >( phase::BELL, time );
	manager->add_system< ecs::DebrisSystem >( phase::DEBRIS, physics, time );
	manager->add_system< ecs::HidingSystem >( phase::HIDING, time );
	manager->add_system< ecs::EscapeSystem >( phase::ESCAPE );
	manager->add_system< ecs::PostureSystem >( phase::POSTURE, physics, time );
	manager->add_system< ecs::BalanceSystem >( phase::BALANCE, time );
	manager->add_system< ecs::BinocularsSystem >( phase::BINOCULARS, time );
	manager->add_system< ecs::FallViewSystem >( phase::FALL_VIEW, time );
	manager->add_system< ecs::BellViewSystem >( phase::BELL_VIEW );
	manager->add_system< ecs::PlayerViewSystem >( phase::PLAYER_VIEW, time );
	manager->add_system< ecs::ZiplineSystem >( phase::ZIPLINE, time );
	manager->add_system< ecs::ClimbSystem >( phase::CLIMB, physics, time );
	manager->add_system< ecs::GateSystem >( phase::GATE, time );

	manager->add_system< core::ecs::PhysicsSystem >( phase::PHYSICS, physics, time );
	manager->add_system< ecs::FpsPlayerControlSystem >( phase::PLAYER_CONTROL, get_input(), physics, time );
	manager->add_system< ecs::PerceptionSystem >( phase::PERCEPTION, physics );
	manager->add_system< ecs::AlertSystem >( phase::ALERT, time );
	manager->add_system< ecs::AlarmPropagationSystem >( phase::ALARM_PROPAGATION );
	manager->add_system< ecs::PatrolSystem >( phase::PATROL, time );
	manager->add_system< ecs::ParticleEffectSystem >( phase::PARTICLE_EFFECT, time, physics, graphics );

	manager->add_system< ecs::FocusGlowSystem >( phase::FOCUS_GLOW, graphics, time );
	manager->add_system< ecs::StageVisualSystem >( phase::STAGE_VISUAL, time );
	manager->add_system< ecs::SwaySystem >( phase::SWAY, time );
	manager->add_system< ecs::HeldItemSystem >( phase::HELD_ITEM );
	manager->add_system< ecs::ThrowAimSystem >( phase::THROW_AIM, physics, time );
	manager->add_system< ecs::HideoutViewSystem >( phase::HIDEOUT_VIEW );
	manager->add_system< ecs::ReplaySystem >( phase::REPLAY, time );
	manager->add_system< ecs::RobotBodySystem >( phase::ROBOT_BODY, graphics, time );

	manager->add_system< ecs::EnemyFootingSystem >( phase::ENEMY_FOOTING, physics, time );
	manager->add_system< ecs::EnemySenseSystem >( phase::ENEMY_SENSE, physics, time );
	manager->add_system< ecs::EnemySearchSystem >( phase::ENEMY_SEARCH, physics, time );
	manager->add_system< ecs::EnemyPursuitSystem >( phase::ENEMY_PURSUIT, physics, time );
	manager->add_system< ecs::SentrySystem >( phase::SENTRY, physics, time );
	manager->add_system< ecs::EnemyFootstepSystem >( phase::ENEMY_FOOTSTEP, time );
	manager->add_system< ecs::EnemyVoiceSystem >( phase::ENEMY_VOICE, time );
	manager->add_system< ecs::EnemyMotorSystem >( phase::ENEMY_MOTOR );

	manager->add_system< ecs::FallDamageSystem >( phase::FALL_DAMAGE, time );
	manager->add_system< ecs::HealthTimerSystem >( phase::HEALTH_TIMER, time );
	manager->add_system< ecs::GunSystem >( phase::GUN, physics, time );
	manager->add_system< ecs::HealthSystem >( phase::HEALTH, time );
	manager->add_system< ecs::PlayerSpeedSystem >( phase::PLAYER_SPEED );
	manager->add_system< ecs::CatchSystem >( phase::CATCH, physics, time );
	manager->add_system< ecs::SoundMuffleSystem >( phase::SOUND_MUFFLE, physics, time );
	manager->add_system< ecs::SoundSystem >( phase::SOUND, & sound_context_ );

	manager->add_system< core::ecs::RenderSystem >( phase::RENDER, graphics, time, style_lab_.get() );
	manager->add_system< ecs::StyleRenderSystem >( phase::STYLE, graphics, style_lab_.get() );
	manager->add_system< ecs::HaloRenderSystem >( phase::HALO_RENDER, graphics, time );
	manager->add_system< ecs::ParticleEffectRenderSystem >( phase::PARTICLE_EFFECT_RENDER, graphics );
	manager->add_system< ecs::TrailRenderSystem >( phase::TRAIL_RENDER, graphics, physics );
	manager->add_system< ecs::BellRenderSystem >( phase::BELL_RENDER, graphics, physics );
	manager->add_system< ecs::RobotLightSystem >( phase::ROBOT_LIGHT, graphics, physics );
	manager->add_system< ecs::FocusOutlineSystem >( phase::FOCUS_OUTLINE, graphics, physics );
	manager->add_system< ecs::ChaseHudSystem >( phase::HUD, graphics );
}

void ChaseScene::create_player( const chase_stage::Layout& layout )
{
	player_ = get_entity_manager()->create_entity();
	stage_->player_id = get_id( player_ );
	auto* transform = add_transform( player_, to_vector( layout.spawn ) );

	auto* fps = player_->add_component< ecs::FpsPlayerComponent >();
	fps->move_speed   = 5.f;
	fps->fly_enabled  = uses_jet;
	fps->jump_impulse = jump_impulse;

	auto* rb = player_->add_component< RigidBodyComponent >();
	rb->shape_type = RigidBodyShapeType::Capsule;
	rb->shape_size = Vector( 0.3f, 1.0f, 0.f );
	rb->offset = Vector( 0.f, 0.8f, 0.f );
	rb->mass = 70.f;
	rb->angular_factor = Vector( 0.f, 0.f, 0.f );
	rb->friction = 0.f;    // 壁に向かって進み続けても、空中で張り付かない
	rb->collision_group = core::physics::CollisionGroup::Player;
	rb->collision_mask = core::physics::CollisionGroup::All;

	auto* camera = player_->add_component< CameraComponent >();
	camera->eye_offset = Vector( 0.f, 1.5f, 0.f );
	camera->near_clip = 0.03f;    // 目のすぐ前の壁や天井が切れて、向こう側が見えないように

	player_->add_component< ecs::PerceivableComponent >();    // 敵に見つかる物の印
	player_->add_component< ecs::SoundComponent >();
	player_->add_component< ecs::ChaseInputComponent >();
	player_->add_component< ecs::HealthComponent >();
	player_->add_component< ecs::PostureComponent >();
	player_->add_component< ecs::HidingComponent >();
	player_->add_component< ecs::BalanceComponent >();
	player_->add_component< ecs::RideComponent >();
	player_->add_component< ecs::ClimbComponent >();
	player_->add_component< ecs::ViewMoveComponent >();
	player_->add_component< ecs::ToolComponent >()->default_fov = camera->fov;
	player_->add_component< ecs::FocusComponent >()->glow.assign( 1 + enemy_count_ + layout.hideouts.size() + layout.cans.size() + layout.pickups.size() + layout.ziplines.size(), 0.f );

	get_graphics_manager()->set_main_camera_info( transform, camera );
}

void ChaseScene::create_ground( const chase_stage::Layout& layout )
{
	// 跳ぶのに接地の判定を使う。広い箱だと、足元の短い線の判定が誤差で外れるので、当たりは 1 枚を大きくしすぎず、並べて敷く
	constexpr float body_half = 20.f;
	const float half = layout.half + 27.f;
	const int count = static_cast< int >( std::ceil( half / body_half ) );
	for ( int i = 0; i < count * count; ++i )
	{
		auto* body = get_entity_manager()->create_entity();
		add_transform( body, Vector( ( ( i % count ) * 2 + 1 - count ) * body_half, 0.f, ( ( i / count ) * 2 + 1 - count ) * body_half ) );
		add_static_body( body, Vector( body_half, 1.f, body_half ), Vector( 0.f, -1.f, 0.f ) );
	}

	const float size = body_half * static_cast< float >( count );
	const auto box = spawn_surface_box( Vector( 0.f, -0.5f, 0.f ), Vector( size, 0.5f, size ), chase_stage::Paint::Doorway, chase_stage::Skin::Auto, false );
	if ( auto* shader = get_graphics_manager()->resolve_shader( box.shader ) )
	{
		auto* texture = get_graphics_manager()->load_texture( "media/texture/chase/ground.jpg" );
		shader->set_texture_at( 0, texture );
		shader->set_texture_at( 1, texture );
		shader->set_color( "color", core::Color::White );
		shader->set_float( "tile", 3.2f );
	}
}

void ChaseScene::create_tools()
{
	// 視線を遮る煙の球。使い回す
	auto* smoke = get_entity_manager()->create_entity();
	stage_->smoke_id = get_id( smoke );
	add_transform( smoke, underground );
	smoke->add_component< ecs::SmokeComponent >()->radius = 3.5f;

	// 盗む品物 : 空の色の宝石。遠くからでも目が行くよう、ゆっくり明滅し、まわりへ光がにじむ
	core::graphics::ShaderHandle gem_shader;
	auto* gem = spawn_round_model( "chase-gem", "gem", stage_->item_scale, & gem_shader );
	gem->get_component< TransformComponent >()->transform.set_position( stage_->item_position - Vector( 0.f, stage_->item_scale.y() * 0.5f, 0.f ) );
	stage_->item_id = get_id( gem );
	set_glow( * gem, 0, gem_shader, core::Color::White );
	auto* gem_glow = gem->get_component< ecs::GlowComponent >();
	gem_glow->idle = 0.8f;
	for ( int i = 0; i < 8; ++i )    // 縁取りは、宝石の外形に沿わせる（胴まわりと上の面。make_chase_assets.py の make_gem と同じ形）
	{
		const float waist = 0.7853982f * static_cast< float >( i ), table = waist + 0.3926991f;
		gem_glow->outline.push_back( Vector( std::sin( waist ) * 0.50f, 0.62f, std::cos( waist ) * 0.50f ) );
		gem_glow->outline.push_back( Vector( std::sin( table ) * 0.29f, 0.86f, std::cos( table ) * 0.29f ) );
	}
	gem_glow->outline.push_back( Vector( 0.f, 0.08f, 0.f ) );
	auto* gem_light = gem->add_component< ecs::HaloComponent >();
	gem_light->from = gem_light->to = Vector( 0.f, stage_->item_scale.y() * 0.5f, 0.f );
	gem_light->color = core::Color( 0.35f, 0.75f, 1.f, 1.f );
	gem_light->radius = 1.1f;
	gem_light->power = 1.3f;
	gem_light->core = 0.f;
	gem_light->pulse = 0.3f;
	gem_light->pulse_speed = 2.2f;

	// 投げて飛んでいく物。使い回す
	auto add_thrown = [&] ( ecs::ChaseItem kind, int count, const char* model, const char* texture, const Vector& scale )
	{
		for ( int i = 0; i < count; ++i )
		{
			auto* e = spawn_round_model( model, texture, scale );
			e->add_component< ecs::ThrownItemComponent >()->item = kind;
			auto* perceivable = e->add_component< ecs::PerceivableComponent >();
			perceivable->is_hidden = true;    // 鳴るまでは、敵に気づかれない
			perceivable->is_minor = kind == ecs::ChaseItem::Slingshot;
			if ( kind == ecs::ChaseItem::Slingshot ) { e->add_component< ecs::TrailComponent >(); }
			e->add_component< ecs::SoundComponent >();
		}
	};
	const Vector firework_size( 0.24f, 0.24f, 0.24f ), smoke_size( 0.13f, 0.13f, 0.13f ), stone_size( 0.075f, 0.075f, 0.075f );
	add_thrown( ecs::ChaseItem::Firework, ecs::ToolComponent::firework_max, "chase-rat-firework", "rat-firework", firework_size );
	add_thrown( ecs::ChaseItem::Smoke, ecs::ToolComponent::smoke_max, "chase-smoke-ball", "smoke-ball", smoke_size );
	add_thrown( ecs::ChaseItem::Slingshot, 5, "chase-stone", "stone", stone_size );

	// 手に持った物
	auto* held = player_->add_component< ecs::HeldItemComponent >();
	held->firework  = get_id( spawn_round_model( "chase-rat-firework", "rat-firework", Vector( 0.17f, 0.17f, 0.17f ) ) );
	held->smoke     = get_id( spawn_round_model( "chase-smoke-ball", "smoke-ball", Vector( 0.10f, 0.10f, 0.10f ) ) );
	held->slingshot = get_id( spawn_round_model( "chase-slingshot", "sling-wood", Vector( 0.30f, 0.30f, 0.30f ) ) );
	held->stone     = get_id( spawn_round_model( "chase-stone", "stone", Vector( 0.042f, 0.042f, 0.042f ) ) );
	held->umbrella_shaft  = get_id( spawn_round_model( "chase-umbrella-shaft", "umbrella", Vector( 1.f, 1.f, 1.f ) ) );
	held->umbrella_canopy = get_id( spawn_round_model( "chase-umbrella-canopy", "umbrella", Vector( 1.f, 1.f, 1.f ) ) );
	for ( auto& band : held->bands )
	{
		const auto box = spawn_box( underground, Vector( 0.01f, 0.01f, 0.01f ), core::Color( 0.78f, 0.62f, 0.40f, 1.f ), false );
		box.entity->add_component< ecs::StyleForegroundComponent >();
		band = get_id( box.entity );
	}

	player_->add_component< ecs::ThrowAimComponent >();
}

void ChaseScene::create_blocks( const chase_stage::Layout& layout )
{
	std::map< std::size_t, std::vector< ecs::SwayComponent::Part > > boxes;    // 隠れ場所の番号ごとの、段ボール

	for ( const auto& b : layout.blocks )
	{
		const Vector center( ( b.rect.min_x + b.rect.max_x ) * 0.5f, ( b.bottom + b.top ) * 0.5f, ( b.rect.min_z + b.rect.max_z ) * 0.5f );
		const Vector half(   ( b.rect.max_x - b.rect.min_x ) * 0.5f, ( b.top - b.bottom ) * 0.5f, ( b.rect.max_z - b.rect.min_z ) * 0.5f );

		if ( ! b.is_visible )
		{
			// 当たりだけ
			auto* e = get_entity_manager()->create_entity();
			add_transform( e, center );
			add_static_body( e, half, Vector( 0.f, 0.f, 0.f ) );
			continue;
		}

		if ( b.skin == chase_stage::Skin::ClothRed || b.skin == chase_stage::Skin::ClothWhite || b.skin == chase_stage::Skin::ClothYellow )
		{
			create_cloth( center, half, b.paint, b.skin );
			continue;
		}

		const auto box = spawn_surface_box( center, half, b.paint, b.skin, b.is_solid, b.paint != chase_stage::Paint::Hideout );    // 隠れ場所は、注目すると 1 つずつ光る

		for ( std::size_t i = 0; i < layout.hideouts.size() && b.paint == chase_stage::Paint::Hideout; ++i )
		{
			if ( layout.hideouts[ i ].rect.contains( center.x(), center.z(), 0.05f ) && std::abs( b.bottom - layout.hideouts[ i ].floor ) < 2.5f )
			{
				set_glow( * box.entity, 1 + enemy_count_ + i, box.shader, box.color );
				auto* part = box.entity->add_component< ecs::HideoutPartComponent >();
				part->hideout = i;
				part->scale = half * 2.f;
				if ( ! b.is_solid && b.skin == chase_stage::Skin::Cardboard ) { boxes[ i ].push_back( { get_id( box.entity ), center - Vector( 0.f, half.y(), 0.f ) } ); }
			}
		}
	}

	// 段ボールの束は、体が入れる。押し分けて見せる
	for ( auto& [ i, parts ] : boxes )
	{
		const auto& h = layout.hideouts[ i ];
		auto* sway = get_entity_manager()->create_entity()->add_component< ecs::SwayComponent >();
		sway->kind = ecs::SwayComponent::Kind::Stack;
		sway->origin = Vector( ( h.rect.min_x + h.rect.max_x ) * 0.5f, h.floor, ( h.rect.min_z + h.rect.max_z ) * 0.5f );
		sway->size = Vector( h.rect.max_x - h.rect.min_x, 1.35f, h.rect.max_z - h.rect.min_z );
		sway->parts = std::move( parts );
	}

	for ( const auto& p : layout.planks )
	{
		// 両端を屋根に少し載せる（当たりは配置の、描かない細かい段）
		const bool along_x = std::abs( p.high.x - p.low.x ) > std::abs( p.high.z - p.low.z );
		spawn_beam( p.low, p.high, along_x ? p.rect.max_z - p.rect.min_z : p.rect.max_x - p.rect.min_x, 0.09f, 0.3f, chase_stage::Paint::Doorway );
	}
	for ( const auto& r : layout.rails ) { spawn_beam( r.low, r.high, r.width, r.thickness, r.over, r.paint, r.skin ); }

	for ( const auto& b : layout.trap_marks )
	{
		const Vector half( ( b.rect.max_x - b.rect.min_x ) * 0.5f, ( b.top - b.bottom ) * 0.5f, ( b.rect.max_z - b.rect.min_z ) * 0.5f );
		const Vector bottom( ( b.rect.min_x + b.rect.max_x ) * 0.5f, b.bottom, ( b.rect.min_z + b.rect.max_z ) * 0.5f );
		stage_->trap_mark_positions.push_back( bottom );
		auto* mark = spawn_box( bottom + Vector( 0.f, half.y(), 0.f ), half, core::Color( 1.f, 0.30f, 0.22f, 1.f ), false ).entity;

		// 触れてはいけない光だと分かるように、赤く光らせる。柵の棒は線、床の板は面
		auto add_light = [&] ( core::ecs::Entity* entity, const Vector& from, const Vector& to )
		{
			auto* halo = entity->add_component< ecs::HaloComponent >();
			halo->from = from;
			halo->to = to;
			halo->color = core::Color( 1.f, 0.10f, 0.05f, 1.f );
			halo->radius = 0.32f;
			halo->core = 0.022f;
			halo->pulse = 0.28f;
			halo->pulse_speed = 5.f;
			return halo;
		};
		if ( ( std::min )( half.x(), half.z() ) < 0.1f )
		{
			const Vector end = half.x() > half.z() ? Vector( half.x(), 0.f, 0.f ) : Vector( 0.f, 0.f, half.z() );
			add_light( mark, Vector( 0.f, half.y(), 0.f ) - end, Vector( 0.f, half.y(), 0.f ) + end );
		}
		else
		{
			// 床の板 : 板の上の面の全体が光る
			const Vector end = half.x() > half.z() ? Vector( half.x(), 0.f, 0.f ) : Vector( 0.f, 0.f, half.z() ), top( 0.f, half.y() * 2.f + 0.01f, 0.f );
			auto* halo = add_light( mark, top - end, top + end );
			halo->half_width = ( std::min )( half.x(), half.z() );
			halo->radius = 0.45f;
		}
		mark->add_component< ecs::StyleForegroundComponent >();
		stage_->trap_marks.push_back( get_id( mark ) );
	}
}

void ChaseScene::create_cloth( const Vector& center, const Vector& half, chase_stage::Paint paint, chase_stage::Skin skin )
{
	auto* sway = get_entity_manager()->create_entity()->add_component< ecs::SwayComponent >();
	sway->clock = center.x() * 1.37f + center.z() * 2.11f;

	auto add = [&] ( const Vector& part_center, const Vector& part_half )
	{
		auto* entity = spawn_surface_box( part_center, part_half, paint, skin, false, true ).entity;
		entity->add_component< ecs::StyleForegroundComponent >();    // 動くので、手描き風では別に塗る
		sway->parts.push_back( { get_id( entity ), part_center - Vector( 0.f, part_half.y(), 0.f ) } );
	};

	if ( half.y() < 0.1f )
	{
		// 屋台の日よけ
		sway->kind = ecs::SwayComponent::Kind::Canopy;
		sway->origin = center;
		sway->size = half * 2.f;
		add( center, half );
		return;
	}

	// 綱から垂れた布 : 横に切り分けて、しなるようにする
	constexpr int count = 5;
	const bool along_x = half.x() > half.z();
	const float width = ( std::max )( half.x(), half.z() ) * 2.f, length = half.y() * 2.f;
	sway->kind = ecs::SwayComponent::Kind::Hang;
	sway->origin = center + Vector( 0.f, half.y(), 0.f );
	sway->size = Vector( width, length, 0.012f );
	sway->yaw = along_x ? 0.f : 1.5707963f;
	for ( int i = 0; i < count; ++i ) { add( center, Vector( width * 0.5f, length / count * 0.53f, 0.006f ) ); }    // 切れ目が見えないよう、少し重ねる
}

void ChaseScene::create_gates( const chase_stage::Layout& layout )
{
	// 普段は地下に置き、警報で門の位置へ動かす（GateSystem）
	for ( const auto& door : layout.gate_doors )
	{
		const auto& g = door.rect;
		const Vector half( ( g.max_x - g.min_x ) * 0.5f, door.top * 0.5f, ( g.max_z - g.min_z ) * 0.5f );
		const Vector bottom( ( g.min_x + g.max_x ) * 0.5f, 0.f, ( g.min_z + g.max_z ) * 0.5f );

		stage_->gate_door_positions.push_back( bottom );
		stage_->gate_door_heights.push_back( door.top + 0.1f );
		stage_->gate_doors.push_back( get_id( spawn_surface_box( bottom + underground + Vector( 0.f, half.y(), 0.f ), half, chase_stage::Paint::GateDoor, chase_stage::Skin::Auto, true ).entity ) );
	}
}

void ChaseScene::create_hideout_interiors( const chase_stage::Layout& layout )
{
	// 同じ種類・同じ大きさの隠れ場所では、1 組を使い回す（一度に入れるのは 1 か所だけ）
	std::vector< std::size_t > sources;    // 形の番号ごとの、元にした隠れ場所
	for ( std::size_t i = 0; i < layout.hideouts.size(); ++i )
	{
		const auto& h = layout.hideouts[ i ];
		const auto interior_parts = chase_stage::make_interior( h );
		if ( interior_parts.empty() )
		{
			stage_->hideout_interiors.push_back( ecs::ChaseStageComponent::no_interior );
			sources.push_back( i );    // 番号は、隠れ場所の形の数だけ進める
			continue;
		}

		auto is_same = [&] ( std::size_t other )
		{
			const auto& o = layout.hideouts[ other ];
			return o.kind == h.kind && std::abs( ( o.rect.max_x - o.rect.min_x ) - ( h.rect.max_x - h.rect.min_x ) ) < 0.01f && std::abs( ( o.rect.max_z - o.rect.min_z ) - ( h.rect.max_z - h.rect.min_z ) ) < 0.01f;
		};
		const auto found = std::find_if( sources.begin(), sources.end(), is_same );
		const std::size_t interior = static_cast< std::size_t >( found - sources.begin() );
		stage_->hideout_interiors.push_back( interior );
		if ( found != sources.end() ) { continue; }
		sources.push_back( i );

		const float x = ( h.rect.min_x + h.rect.max_x ) * 0.5f, z = ( h.rect.min_z + h.rect.max_z ) * 0.5f;
		for ( const auto& p : interior_parts )
		{
			const Vector half( ( p.rect.max_x - p.rect.min_x ) * 0.5f, ( p.top - p.bottom ) * 0.5f, ( p.rect.max_z - p.rect.min_z ) * 0.5f );
			const auto box = spawn_surface_box( underground, half, chase_stage::Paint::Cover, p.skin, false );
			if ( auto* shader = get_graphics_manager()->resolve_shader( box.shader ) )
			{
				shader->set_color( "color", core::Color( box.color.r() * p.light, box.color.g() * p.light, box.color.b() * p.light, 1.f ) );
				shader->set_float( "grime", 0.f );
			}
			box.entity->add_component< ecs::StyleForegroundComponent >();
			auto* part = box.entity->add_component< ecs::HideoutPartComponent >();
			part->hideout = interior;
			part->is_interior = true;
			part->offset = Vector( ( p.rect.min_x + p.rect.max_x ) * 0.5f - x, p.bottom, ( p.rect.min_z + p.rect.max_z ) * 0.5f - z );
			part->scale = half * 2.f;
		}
	}
}

void ChaseScene::create_beams( const chase_stage::Layout& layout )
{
	// 当たりは配置の箱（見えない）。見た目は、風で揺らすので別に作る（BalanceSystem が動かす）
	for ( const auto& b : layout.beams )
	{
		const Vector center( ( b.rect.min_x + b.rect.max_x ) * 0.5f, b.top - 0.08f, ( b.rect.min_z + b.rect.max_z ) * 0.5f );
		const Vector half( ( b.rect.max_x - b.rect.min_x ) * 0.5f, 0.08f, ( b.rect.max_z - b.rect.min_z ) * 0.5f );
		stage_->beam_ids.push_back( get_id( spawn_surface_box( center, half, chase_stage::Paint::Doorway, chase_stage::Skin::Auto, false ).entity ) );
	}
}

core::ecs::Entity* ChaseScene::spawn_round_model( const char* model, const char* texture, const Vector& scale, core::graphics::ShaderHandle* shader )
{
	auto* e = get_entity_manager()->create_entity();
	add_transform( e, underground )->scale = scale;
	e->add_component< RenderComponent >();
	e->add_component< ModelComponent >();
	auto* painted = clone_painted_shader( texture, texture );
	painted->set_float( "fit", 3.f );    // モデルの UV
	const auto handle = set_shader( * e, painted, model );
	if ( shader ) { * shader = handle; }
	e->add_component< ecs::StyleForegroundComponent >();    // 小さいので、水彩でもにじませない
	return e;
}

void ChaseScene::create_noise_props( const chase_stage::Layout& layout )
{
	namespace size = ecs::noise_prop;
	auto add_prop = [&] ( core::ecs::Entity* e, ecs::NoisePropComponent::Kind kind, const Vector& home, float yaw )
	{
		auto* prop = e->add_component< ecs::NoisePropComponent >();
		prop->kind = kind;
		prop->home = home;
		prop->home_yaw = yaw;
		auto* perceivable = e->add_component< ecs::PerceivableComponent >();
		perceivable->is_hidden = true;    // 鳴るまでは、敵に気づかれない
		perceivable->is_minor = true;
		e->add_component< ecs::SoundComponent >();
		return prop;
	};

	for ( const auto& p : layout.cans )
	{
		const std::size_t index = stage_->cans.size();
		core::graphics::ShaderHandle shader;
		auto* can = spawn_round_model( "chase-can", "can", Vector( 1.f, 1.f, 1.f ), & shader );
		add_prop( can, ecs::NoisePropComponent::Kind::Can, to_vector( p ) + Vector( 0.f, size::can_radius + 0.002f, 0.f ), 0.7f + 1.9f * static_cast< float >( index ) );
		set_glow( * can, 1 + enemy_count_ + layout.hideouts.size() + index, shader, core::Color::White );
		can->get_component< ecs::GlowComponent >()->bottom = -0.5f;
		stage_->cans.push_back( get_id( can ) );
	}

	// 落ちている道具。遠くからでも気づくよう、ゆっくり明滅する
	for ( const auto& pickup_plan : layout.pickups )
	{
		using Kind = chase_stage::Pickup::Kind;
		const std::size_t index = stage_->pickups.size(), object = 1 + enemy_count_ + layout.hideouts.size() + layout.cans.size() + index;
		const Vector floor = to_vector( pickup_plan.position );
		core::ecs::Entity* first = nullptr;
		ecs::ToolPickupComponent* pickup = nullptr;
		auto add_part = [&] ( const char* model, const char* texture, const Vector& offset, const Vector& scale, float pitch )
		{
			core::graphics::ShaderHandle shader;
			auto* e = spawn_round_model( model, texture, scale, & shader );
			core::math::Quaternion q;
			q.set_yaw_pitch_roll( ( pitch > 0.f ? 0.f : offset.x() * 40.f ) + static_cast< float >( index ), pitch, 0.f );
			auto* transform = e->get_component< TransformComponent >();
			transform->transform.set_rotation( q );
			transform->transform.set_position( floor + offset );
			set_glow( * e, object, shader, core::Color::White );
			auto* glow = e->get_component< ecs::GlowComponent >();
			glow->bottom = -0.5f;
			glow->idle = 0.7f;
			if ( ! first )
			{
				first = e;
				pickup = e->add_component< ecs::ToolPickupComponent >();
				pickup->home = floor + offset;
				return;
			}
			pickup->extras.push_back( get_id( e ) );
			pickup->extra_homes.push_back( floor + offset );
		};
		auto cube = [] ( float size ) { return Vector( size, size, size ); };
		switch ( pickup_plan.kind )
		{
		case Kind::Stone:
			add_part( "chase-stone", "stone", Vector( 0.f, 0.055f, 0.f ), cube( 0.16f ), 0.f );
			add_part( "chase-stone", "stone", Vector( 0.13f, 0.042f, 0.05f ), cube( 0.115f ), 0.f );
			add_part( "chase-stone", "stone", Vector( -0.04f, 0.038f, 0.13f ), cube( 0.115f ), 0.f );
			pickup->item = ecs::ChaseItem::Slingshot;
			pickup->count = 3;
			break;
		case Kind::Firework:
			add_part( "chase-rat-firework", "rat-firework", Vector( 0.f, 0.032f, 0.f ), cube( 0.34f ), 0.f );
			pickup->item = ecs::ChaseItem::Firework;
			pickup->count = 1;
			break;
		case Kind::Smoke:
			add_part( "chase-smoke-ball", "smoke-ball", Vector( 0.f, 0.10f, 0.f ), cube( 0.20f ), 0.f );
			pickup->item = ecs::ChaseItem::Smoke;
			pickup->count = 1;
			break;
		case Kind::Umbrella:    // 畳んで、横に寝かせる
			add_part( "chase-umbrella-canopy", "umbrella", Vector( 0.f, 0.08f, 0.f ), Vector( 0.09f, 1.f, 0.09f ), 1.5708f );
			add_part( "chase-umbrella-shaft", "umbrella", Vector( 0.f, 0.08f, 0.f ), Vector( 1.f, 1.f, 1.f ), 1.5708f );
			pickup->item = ecs::ChaseItem::Umbrella;
			pickup->count = 1;
			break;
		}
		stage_->pickups.push_back( get_id( first ) );
	}

	// 落ちて割れる物（植木鉢・瓶）
	auto add_breakable = [&] ( const chase_stage::Pot& p, ecs::NoisePropComponent::Kind kind, const char* model, const char* texture, float shard_size )
	{
		core::graphics::ShaderHandle shader;
		auto* e = spawn_round_model( model, texture, Vector( 1.f, 1.f, 1.f ), & shader );
		if ( kind == ecs::NoisePropComponent::Kind::Bottle )
		{
			// 狙える物だと遠くから気づくよう、落ちている道具と同じく、ゆっくり明滅する。右クリックの相手にはならない
			set_glow( * e, 1 + enemy_count_ + layout.hideouts.size() + layout.cans.size() + layout.pickups.size(), shader, core::Color::White );
			e->get_component< ecs::GlowComponent >()->bottom = -0.5f;
			e->get_component< ecs::GlowComponent >()->idle = 0.7f;
		}
		auto* prop = add_prop( e, kind, to_vector( p.position ), std::atan2( p.fall_x, p.fall_z ) );
		prop->fall_direction = Vector( p.fall_x, 0.f, p.fall_z );
		for ( int i = 0; i < 9; ++i )
		{
			const float s = shard_size * ( 1.f + 0.3f * static_cast< float >( i % 4 ) );
			auto* shard = spawn_round_model( "chase-shard", texture, Vector( s, s, s ) );
			shard->add_component< ecs::DebrisComponent >();
			prop->shards.push_back( get_id( shard ) );
		}
		return prop;
	};
	for ( const auto& p : layout.pots )
	{
		add_breakable( p, ecs::NoisePropComponent::Kind::Pot, "chase-pot", "pot", 0.10f )->plant_id = get_id( spawn_round_model( "chase-plant", "leaf", Vector( 0.40f, 0.36f, 0.40f ) ) );
	}
	for ( const auto& p : layout.bottles ) { add_breakable( p, ecs::NoisePropComponent::Kind::Bottle, "chase-bottle", "bottle", 0.065f ); }
}

void ChaseScene::create_props( const chase_stage::Layout& layout )
{
	for ( const auto& light : layout.lights )
	{
		auto* e = get_entity_manager()->create_entity();
		add_transform( e, to_vector( light.from ) );
		auto* halo = e->add_component< ecs::HaloComponent >();
		halo->to = to_vector( light.to ) - to_vector( light.from );
		halo->color = core::Color( light.r, light.g, light.b, 1.f );
		halo->radius = light.radius;
		halo->pulse = 0.35f;
		halo->pulse_speed = 1.6f;
		if ( light.is_fed_by_item ) { e->add_component< ecs::ItemPoweredComponent >(); }
	}

	namespace size = ecs::noise_prop;
	using Kind = chase_stage::Prop::Kind;
	for ( const auto& p : layout.props )
	{
		auto add = [&] ( const char* model, const char* texture, const Vector& scale )
		{
			auto* transform = spawn_round_model( model, texture, scale * p.scale )->get_component< TransformComponent >();
			core::math::Quaternion q;
			q.set_yaw_pitch_roll( p.yaw, p.pitch, 0.f );
			transform->transform.set_rotation( q );
			transform->transform.set_position( to_vector( p.position ) );
		};
		switch ( p.kind )
		{
		case Kind::ClosedUmbrella:
		case Kind::OpenUmbrella:
			add( "chase-umbrella-canopy", "umbrella", p.kind == Kind::OpenUmbrella ? Vector( 1.f, 1.f, 1.f ) : Vector( 0.09f, 1.f, 0.09f ) );
			add( "chase-umbrella-shaft", "umbrella", Vector( 1.f, 1.f, 1.f ) );
			break;
		case Kind::Pot:       add( "chase-pot", "pot", Vector( size::pot_radius * 2.f, size::pot_height, size::pot_radius * 2.f ) ); break;
		case Kind::Can:       add( "chase-can", "can", Vector( size::can_length, size::can_radius * 2.f, size::can_radius * 2.f ) ); break;
		case Kind::Slingshot: add( "chase-slingshot", "sling-wood", Vector( 0.3f, 0.3f, 0.3f ) ); break;
		case Kind::Firework:  add( "chase-rat-firework", "rat-firework", Vector( 0.34f, 0.34f, 0.34f ) ); break;
		}
	}
}

void ChaseScene::create_bells_and_ziplines( const chase_stage::Layout& layout )
{
	for ( const auto& p : layout.bells )
	{
		auto* bell = spawn_round_model( "chase-bell", "brass", Vector( 0.75f, 0.75f, 0.75f ) * p.size );
		bell->get_component< TransformComponent >()->transform.set_position( to_vector( p.position ) );
		auto* state = bell->add_component< ecs::BellComponent >();
		state->size = p.size;
		state->loudness = p.loudness;
		state->yaw = p.swing_yaw;
		auto* halo = bell->add_component< ecs::HaloComponent >();    // 鳴ると光る（明るさは BellSystem）
		halo->from = halo->to = Vector( 0.f, - ecs::BellComponent::drop * p.size, 0.f );
		halo->color = core::Color( 1.f, 0.80f, 0.30f, 1.f );
		halo->radius = 1.3f * p.size;
		halo->front = 0.6f * p.size;
		halo->power = halo->core = 0.f;
		if ( p.is_great ) { state->sound = "bell-great"; state->period = 1.65f; }
		auto* perceivable = bell->add_component< ecs::PerceivableComponent >();
		perceivable->is_hidden = true;    // 鳴るまでは、敵に気づかれない
		perceivable->is_minor = true;     // 見つかって追われている間は、気をそらせない
		bell->add_component< ecs::SoundComponent >();
	}

	for ( std::size_t i = 0; i < layout.ziplines.size(); ++i )
	{
		const auto& line = layout.ziplines[ i ];
		spawn_beam( line.from, line.to, 0.035f, 0.035f, 0.f, chase_stage::Paint::Iron );

		// 取っ手 : 進む向きに直角な、短い棒
		const auto handle = spawn_box( to_vector( line.from ), Vector( 0.24f, 0.03f, 0.03f ), core::Color( 0.95f, 0.55f, 0.12f, 1.f ), false );
		core::math::Quaternion q;
		q.set_yaw_pitch_roll( std::atan2( line.to.x - line.from.x, line.to.z - line.from.z ), 0.f, 0.f );
		handle.entity->get_component< TransformComponent >()->transform.set_rotation( q );
		handle.entity->add_component< ecs::StyleForegroundComponent >();
		set_glow( * handle.entity, 1 + enemy_count_ + layout.hideouts.size() + layout.cans.size() + layout.pickups.size() + i, handle.shader, core::Color( 0.95f, 0.55f, 0.12f, 1.f ) );
		stage_->zipline_handles.push_back( get_id( handle.entity ) );
	}
}

void ChaseScene::create_enemy( const chase_stage::EnemyPlan& plan )
{
	using Kind = chase_stage::RobotKind;
	const bool is_armed = plan.kind == Kind::Gunner, is_gatekeeper = plan.kind == Kind::Gatekeeper;

	// 種類ごとの色 : 銃を撃つ物は暗い緑、撃たない物は白、門番は黄と黒のしま
	const core::Color paint = is_gatekeeper ? core::Color( 1.25f, 0.84f, 0.16f, 1.f ) : is_armed ? core::Color( 0.46f, 0.52f, 0.34f, 1.f ) : core::Color::White;
	const Vector body_size = is_gatekeeper ? ecs::robot::gatekeeper_size : ecs::robot::body_size;

	const bool is_sentry = ! plan.posts.empty();
	const Vector start = to_vector( is_sentry ? plan.posts.front().position : plan.patrol.front() );
	const std::size_t index = stage_->enemies.size();
	auto* e = get_entity_manager()->create_entity();
	stage_->enemies.push_back( get_id( e ) );
	add_transform( e, start )->scale = body_size;
	e->add_component< RenderComponent >();
	e->add_component< ModelComponent >();

	auto* perception = e->add_component< ecs::PerceptionComponent >();
	perception->eye_height = 1.0f;
	perception->cone.view_distance       = 18.f;
	perception->cone.horizontal_half_fov = 1.0472f;    // 60 度
	perception->cone.vertical_up_limit   = 0.3491f;    // 20 度

	auto* alert = e->add_component< ecs::AlertComponent >();
	alert->decay_per_sec = 0.2f;     // 既定（0.3）より、あきらめるのを遅くする
	alert->gain_per_sec  = 1.25f;    // 既定（1.5）より、気づかれるまでの猶予を長くする

	auto* patrol = e->add_component< ecs::PatrolComponent >();
	patrol->move_speed    = 2.5f;
	patrol->is_stationed  = is_sentry;
	patrol->keeps_to_path = true;
	patrol->crossings     = stage_->crossings;
	patrol->navmesh       = navmesh_.get();

	e->add_component< ecs::SoundComponent >();
	auto* pursuit = e->add_component< ecs::PursuitComponent >();
	pursuit->home = start;
	pursuit->chase_speed = is_armed ? chase_run::chaser_speed : chase_run::catcher_speed;
	if ( is_gatekeeper )
	{
		pursuit->catch_radius = 2.8f;    // 腕が長く、すぐにつかむ。見られたまま脇を走り抜けることはできない
		pursuit->reach_time = 0.25f;
	}
	pursuit->view_distance = is_sentry ? 14.f : 18.f;
	if ( is_sentry || kind_ == StageKind::Large ) { pursuit->alert_view_rate = 20.f / 14.f; }
	if ( kind_ == StageKind::Large ) { pursuit->wary_time = 40.f; }
	for ( const auto& p : plan.patrol ) { pursuit->route.push_back( to_vector( p ) ); }
	patrol->waypoints = pursuit->route;
	e->add_component< ecs::FootingComponent >()->prev_position = start;
	e->add_component< ecs::GunComponent >()->is_armed = is_armed;
	e->add_component< ecs::VoiceComponent >()->index = index;
	if ( is_sentry )
	{
		auto* sentry = e->add_component< ecs::SentryComponent >();
		sentry->area = plan.area;
		sentry->posts = plan.posts;
		sentry->is_gatekeeper = is_gatekeeper;
		sentry->view_half_angle = plan.view_half_angle;
	}

	// 体 : 胴は敵の Entity 自身。ほかの部分は飾りの Entity で、RobotBodySystem が動かす
	auto* body = e->add_component< ecs::RobotBodyComponent >();
	body->size = body_size;
	body->shader = set_shader( * e, clone_painted_shader( is_gatekeeper ? "robot-body-gate" : "robot-body", "robot-plain" ) );
	set_glow( * e, 1 + index, body->shader, paint );

	auto add = [&] ( const Vector& size, const core::Color& color )
	{
		const auto box = spawn_box( underground, size * 0.5f, color, false );
		body->parts.push_back( { get_id( box.entity ), size, box.shader } );
	};
	auto add_painted = [&] ( const Vector& size, const char* side, const char* top, const core::Color& color = core::Color::White )
	{
		auto* part = get_entity_manager()->create_entity();
		add_transform( part, underground )->scale = size;
		part->add_component< RenderComponent >();
		part->add_component< ModelComponent >();
		auto* shader = clone_painted_shader( side, top );
		shader->set_color( "color", color );
		body->parts.push_back( { get_id( part ), size, set_shader( * part, shader ) } );
		return part;
	};

	const float head_size = is_gatekeeper ? 0.42f : 0.34f;
	auto* head = add_painted( Vector( head_size, head_size, head_size ), "robot-head", "robot-plain" );
	set_glow( * head, 1 + index, body->parts.back().shader, paint );
	add( Vector( 0.28f, 0.08f, 0.06f ), core::Color( 1.f, 0.95f, 0.75f, 1.f ) );    // 目（どちらを見ているか）
	const Vector left_arm = is_gatekeeper ? Vector( 0.29f, 0.29f, 0.98f ) : Vector( 0.19f, 0.19f, 0.64f ), right_arm = is_gatekeeper ? Vector( 0.30f, 0.30f, 1.0f ) : Vector( 0.20f, 0.20f, 0.68f );
	const Vector hand = is_gatekeeper ? Vector( 0.40f, 0.17f, 0.34f ) : Vector( 0.27f, 0.10f, 0.22f );
	const core::Color hand_color( 0.95f, 0.45f, 0.10f, 1.f );
	add_painted( left_arm, "robot-arm", "robot-plain", paint );
	add_painted( right_arm, "robot-arm", "robot-plain", paint );
	if ( is_armed ) { add_painted( Vector( 0.12f, 0.15f, 0.56f ), "robot-gun", "robot-gun" ); }    // 腕と面が重なるとちらつくので、腕（太さ 0.20）より一回り細くして、中から出す
	else            { add_painted( hand, "robot-plain", "robot-plain", hand_color ); }             // 銃の代わりに、大きな手
	add( Vector( 0.13f, 0.12f, 0.13f ), core::Color::White );                       // 頭の上の灯（後ろからでも状態が分かる）
	add( Vector( 0.16f, 0.10f, 0.05f ), core::Color::White );                       // 胸の灯
	set_glow( * add_painted( Vector( 0.42f, 0.42f, 0.05f ), "switch-plate", "robot-plain" ), 1 + index, body->parts.back().shader, core::Color::White );    // 背中のスイッチの台
	{
		const Vector size( 0.27f, 0.27f, 0.11f );
		core::graphics::ShaderHandle shader;
		auto* button = spawn_round_model( "chase-button", "robot-plain", size, & shader );    // 大きな赤い押しボタン。石を当てるか、手で押すと止まる
		body->parts.push_back( { get_id( button ), size, shader } );
	}

	if ( ! is_armed ) { add_painted( hand, "robot-plain", "robot-plain", hand_color ); }    // 左手

	e->add_component< ecs::StyleForegroundComponent >();
	for ( const auto& part : body->parts ) { auto* entity = get_entity_manager()->find( part.entity_id ); if ( ! entity->get_component< ecs::StyleForegroundComponent >() ) { entity->add_component< ecs::StyleForegroundComponent >(); } }
}

void ChaseScene::build_navmesh( const chase_stage::Layout& layout )
{
	NavMeshBoxes boxes;
	boxes.add_ground( layout.half );    // 敵は外壁の外へ出ない

	for ( const auto& b : layout.blocks )
	{
		if ( ! b.is_visible ) { continue; }

		const Vector center( ( b.rect.min_x + b.rect.max_x ) * 0.5f, 0.f, ( b.rect.min_z + b.rect.max_z ) * 0.5f );
		const Vector half( ( b.rect.max_x - b.rect.min_x ) * 0.5f, 0.f, ( b.rect.max_z - b.rect.min_z ) * 0.5f );

		// 箱の中は空洞として扱われ、床が歩ける所として残る。敵が壁の中へ入らないよう、1m ごとに床を張って埋める
		auto fill = [&] ( float bottom ) { for ( float y = bottom + 1.f; y < b.top - 0.5f; y += 1.f ) { boxes.add_box( center, half, y - 0.1f, y ); } };

		// 屋根や入口の上の壁は、地面の道をふさがない（渡すと、その下の床が歩けなくなる）
		if ( b.blocks_path )
		{
			boxes.add_box( center, half, 0.05f, b.top );

			fill( 0.f );
		}
		else if ( b.is_solid && b.bottom >= 2.5f )    // 建物の屋根・煙突・踏み台・上の階の壁
		{
			boxes.add_box( center, half, b.bottom, b.top );
			fill( b.bottom );
		}
	}

	// 階段・板・飛び降りる所は、端から端へ渡す
	std::vector< core::nav::OffMeshLink > links;
	for ( const auto& p : layout.climbs )
	{
		core::nav::OffMeshLink link{ to_vector( p.high ), to_vector( p.low ) };
		link.bidirectional = p.kind != chase_stage::Climb::Kind::Drop;
		links.push_back( link );
		stage_->crossings.push_back( { link.start, link.end, p.kind != chase_stage::Climb::Kind::Walk, p.via ? std::optional< Vector >( to_vector( * p.via ) ) : std::nullopt } );
	}

	core::nav::NavMeshBuildConfig config;
	config.cell_size = 0.15f;    // 幅 1.5m ほどのすき間も通れるようにする
	config.agent_radius = 0.5f;

	navmesh_ = std::make_unique< core::nav::NavMesh >();
	navmesh_->set_off_mesh_links( links );
	navmesh_->build( boxes.get_vertices().data(), boxes.get_vertex_count(), boxes.get_triangles().data(), boxes.get_triangle_count(), config );
	stage_->navmesh = navmesh_.get();
}

ChaseScene::Box ChaseScene::spawn_box( const Vector& center, const Vector& half, const core::Color& color, bool is_solid )
{
	auto* e = get_entity_manager()->create_entity();

	// box-1x1x1 は底面が原点（y は 0..1）。中心が center に来るよう、底を下げて置く
	add_transform( e, center - Vector( 0.f, half.y(), 0.f ) )->scale = half * 2.f;
	e->add_component< RenderComponent >();
	e->add_component< ModelComponent >();

	auto* shader = get_graphics_manager()->clone_shader( get_graphics_manager()->get_shader( "lit_unicolor" ) );
	shader->set_color( "color", color );
	const auto handle = set_shader( * e, shader );

	if ( is_solid ) { add_static_body( e, half, Vector( 0.f, half.y(), 0.f ) ); }
	return { e, handle, color };
}

ChaseScene::Box ChaseScene::spawn_surface_box( const Vector& center, const Vector& half, chase_stage::Paint paint, chase_stage::Skin skin, bool is_solid, bool is_shared )
{
	const auto surface = get_surface( paint, skin );

	auto* e = get_entity_manager()->create_entity();
	add_transform( e, center - Vector( 0.f, half.y(), 0.f ) )->scale = half * 2.f;
	e->add_component< RenderComponent >();
	e->add_component< ModelComponent >();

	if ( is_solid ) { add_static_body( e, half, Vector( 0.f, half.y(), 0.f ) ); }
	if ( const auto found = shared_models_.find( { paint, skin } ); is_shared && found != shared_models_.end() )
	{
		e->get_component< ModelComponent >()->model = found->second;
		return { e, core::graphics::ShaderHandle(), surface.color };
	}

	auto* shader = clone_painted_shader( surface.side, surface.top );
	shader->set_color( "color", surface.color );
	shader->set_float( "tile", surface.tile );
	const bool is_facade = skin == chase_stage::Skin::Facade;    // 窓は、1 階に 1 段
	shader->set_float( "fit", is_facade && kind_ == StageKind::Large ? 5.f : surface.fit );    // 100m のステージの建物は、どれも階の高さで積んである
	shader->set_float( "storey", is_facade ? chase_stage::storey_height : 0.f );
	shader->set_float( "grime", surface.grime );
	const auto handle = set_shader( * e, shader );
	if ( is_shared ) { shared_models_[ { paint, skin } ] = e->get_component< ModelComponent >()->model; }
	return { e, handle, surface.color };
}

void ChaseScene::spawn_beam( const chase_stage::Point& from, const chase_stage::Point& to_point, float width, float thickness, float over, chase_stage::Paint paint, chase_stage::Skin skin )
{
	const Vector low( from.x, from.y, from.z ), high( to_point.x, to_point.y, to_point.z );
	const Vector to = high - low;
	const float  run = std::hypot( to.x(), to.z() );
	const float  yaw = std::atan2( to.x(), to.z() ), pitch = - std::atan2( to.y(), run );

	auto* e = spawn_surface_box( Vector( 0.f, 0.f, 0.f ), Vector( width * 0.5f, thickness * 0.5f, to.length() * 0.5f + over ), paint, skin, false, true ).entity;
	auto* transform = e->get_component< TransformComponent >();
	core::math::Quaternion q;
	q.set_yaw_pitch_roll( yaw, pitch, 0.f );
	const Vector up( std::sin( pitch ) * std::sin( yaw ), std::cos( pitch ), std::sin( pitch ) * std::cos( yaw ) );
	transform->transform.set_rotation( q );
	transform->transform.set_position( ( low + high ) * 0.5f + Vector( 0.f, 0.03f, 0.f ) - up * thickness );
}

core::graphics::Shader* ChaseScene::clone_painted_shader( const char* side, const char* top ) const
{
	auto* graphics = get_graphics_manager();
	auto* shader = graphics->clone_shader( graphics->get_shader( "box_surface" ) );
	auto path = [] ( const char* file ) { return "media/texture/chase/" + string_t( file ) + ".jpg"; };
	shader->set_texture_at( 0, graphics->load_texture( path( side ).c_str() ) );
	shader->set_texture_at( 1, graphics->load_texture( path( top ).c_str() ) );
	shader->set_float( "fit", 2.f );    // 1 面に 1 枚
	return shader;
}

core::graphics::ShaderHandle ChaseScene::set_shader( core::ecs::Entity& entity, core::graphics::Shader* shader, const char* model_name )
{
	auto* graphics = get_graphics_manager();
	auto* model = graphics->clone_model( graphics->load_model( model_name ) );
	model->set_shader_at( 0, shader );
	entity.get_component< ModelComponent >()->model = graphics->get_model_handle( model );

	cloned_models_.push_back( graphics->get_model_handle( model ) );
	cloned_shaders_.push_back( graphics->get_shader_handle_of( shader ) );
	return cloned_shaders_.back();
}

void ChaseScene::set_glow( core::ecs::Entity& entity, std::size_t object, core::graphics::ShaderHandle shader, const core::Color& color )
{
	auto* glow = entity.add_component< ecs::GlowComponent >();
	glow->object = object;
	glow->shader = shader;
	glow->color = color;
}

void ChaseScene::update()
{
	Scene::update();

	get_fader()->update();
	get_graphics_manager()->clear_debug_bullet();

	// 音を聞く所は、プレイヤーの目
	{
		const auto& transform = player_->get_component< TransformComponent >()->transform;
		const Vector eye = transform.get_position() + player_->get_component< CameraComponent >()->eye_offset;
		const Vector forward = transform.forward(), up = transform.up();
		auto* sm = get_sound_manager();
		sm->set_listener_position( core::Vector3( eye.x(), eye.y(), eye.z() ) );
		sm->set_listener_orientation( core::Vector3( forward.x(), forward.y(), forward.z() ), core::Vector3( up.x(), up.y(), up.z() ) );
		sm->commit();
	}

	get_entity_manager()->update();
}

void ChaseScene::render()
{
	get_entity_manager()->render();
	get_graphics_manager()->render_debug_bullet();
	style_lab_->render_gui();
}

void ChaseScene::on_function_key_down( int key )
{
	style_lab_->on_function_key_down( key );
	if ( key == 8 ) { set_next_scene( kind_ == StageKind::Small ? large_name : name ); }
}

} // namespace blue_sky
