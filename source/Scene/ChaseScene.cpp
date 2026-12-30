#include "ChaseScene.h"
#include "ChaseSceneParts.h"
#include "NavMeshBoxes.h"

#include <blue_sky/chase/ChaseSoundFile.h>
#include <blue_sky/chase/ChaseStageLayoutLarge.h>
#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/chase/Floor.h>
#include <blue_sky/ecs/component/chase/ChaseRunComponent.h>
#include <blue_sky/ecs/component/chase/ChaseStageComponent.h>
#include <blue_sky/ecs/system/AlarmPropagationSystem.h>
#include <blue_sky/ecs/system/AlertSystem.h>
#include <blue_sky/ecs/system/chase/BalanceSystem.h>
#include <blue_sky/ecs/system/chase/BellRenderSystem.h>
#include <blue_sky/ecs/system/chase/BellSystem.h>
#include <blue_sky/ecs/system/chase/BellViewSystem.h>
#include <blue_sky/ecs/system/chase/BinocularsSystem.h>
#include <blue_sky/ecs/system/chase/CatchSystem.h>
#include <blue_sky/ecs/system/chase/ChaseHudSystem.h>
#include <blue_sky/ecs/system/chase/ChaseInputSystem.h>
#include <blue_sky/ecs/system/chase/ChasePhase.h>
#include <blue_sky/ecs/system/chase/ChaseRunSystem.h>
#include <blue_sky/ecs/system/chase/ClimbSystem.h>
#include <blue_sky/ecs/system/chase/DebrisSystem.h>
#include <blue_sky/ecs/system/chase/EnemyFootingSystem.h>
#include <blue_sky/ecs/system/chase/EnemyFootstepSystem.h>
#include <blue_sky/ecs/system/chase/EnemyMotorSystem.h>
#include <blue_sky/ecs/system/chase/EnemyPursuitSystem.h>
#include <blue_sky/ecs/system/chase/EnemySearchSystem.h>
#include <blue_sky/ecs/system/chase/EnemySenseSystem.h>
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
#include <blue_sky/ecs/system/chase/HeldItemSystem.h>
#include <blue_sky/ecs/system/chase/HideoutViewSystem.h>
#include <blue_sky/ecs/system/chase/HidingSystem.h>
#include <blue_sky/ecs/system/chase/InteractSystem.h>
#include <blue_sky/ecs/system/chase/ItemPoweredSystem.h>
#include <blue_sky/ecs/system/chase/NoisePropSystem.h>
#include <blue_sky/ecs/system/chase/PlayerNoiseSystem.h>
#include <blue_sky/ecs/system/chase/PlayerSpeedSystem.h>
#include <blue_sky/ecs/system/chase/PlayerViewSystem.h>
#include <blue_sky/ecs/system/chase/PostureSystem.h>
#include <blue_sky/ecs/system/chase/ReplaySystem.h>
#include <blue_sky/ecs/system/chase/RobotBodySystem.h>
#include <blue_sky/ecs/system/chase/RobotLightSystem.h>
#include <blue_sky/ecs/system/chase/SentrySystem.h>
#include <blue_sky/ecs/system/chase/SoundMuffleSystem.h>
#include <blue_sky/ecs/system/chase/StageVisualSystem.h>
#include <blue_sky/ecs/system/chase/SwaySystem.h>
#include <blue_sky/ecs/system/chase/ThrowAimSystem.h>
#include <blue_sky/ecs/system/chase/ThrownItemSystem.h>
#include <blue_sky/ecs/system/chase/ThrowSystem.h>
#include <blue_sky/ecs/system/chase/ToolSystem.h>
#include <blue_sky/ecs/system/chase/TrailRenderSystem.h>
#include <blue_sky/ecs/system/chase/TrailSystem.h>
#include <blue_sky/ecs/system/chase/TrapSystem.h>
#include <blue_sky/ecs/system/chase/ZiplineSystem.h>
#include <blue_sky/ecs/system/FpsPlayerControlSystem.h>
#include <blue_sky/ecs/system/HaloRenderSystem.h>
#include <blue_sky/ecs/system/ParticleEffectRenderSystem.h>
#include <blue_sky/ecs/system/ParticleEffectSystem.h>
#include <blue_sky/ecs/system/PatrolSystem.h>
#include <blue_sky/ecs/system/PerceptionSystem.h>
#include <blue_sky/ecs/system/SoundSystem.h>
#include <blue_sky/ecs/system/StyleRenderSystem.h>
#include <blue_sky/Fader.h>
#include <blue_sky/GameMain.h>
#include <blue_sky/graphics/GraphicsManager.h>
#include <blue_sky/graphics/StyleLab.h>
#include <blue_sky/Input.h>

#include <core/ecs/component/CameraComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/ecs/EntityManager.h>
#include <core/ecs/system/PhysicsSystem.h>
#include <core/ecs/system/RenderSystem.h>
#include <core/ecs/system/SunShadowSystem.h>
#include <core/sound/Sound.h>
#include <core/sound/SoundManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky
{

namespace
{

/// 100m のステージをファイルから組み立てる。書き間違いは、行の番号と理由をログに出して、その行だけ飛ばす
chase_stage::Layout load_large_layout()
{
	const auto file = chase_stage::load_stage_file( chase_stage::LARGE_STAGE_FILE );
	for ( const auto& w : file.warnings ) { debug_log( "[ChaseStage] " + w ); }
	return chase_stage::make_large_layout( file );
}

/// @param viewpoint 始める場所と向き（開発用。無ければ配置のとおり）
chase_stage::Layout make_stage_layout( ChaseScene::StageKind kind, const std::optional< dev::DevOptions::Viewpoint >& viewpoint )
{
	auto layout = kind == ChaseScene::StageKind::Large ? load_large_layout() : chase_stage::make_layout();

	if ( viewpoint )
	{
		layout.spawn = { viewpoint->x, viewpoint->y, viewpoint->z };
		layout.spawn_yaw = math::degree_to_radian( viewpoint->yaw );
		layout.spawn_pitch = math::degree_to_radian( viewpoint->pitch );
	}

	return layout;
}

} // namespace

ChaseScene::ChaseScene( GameMain& game_main, StageKind kind )
	: Scene( game_main )
	, kind_( kind )
{
	get_graphics_manager()->load_paper_textures();
	get_graphics_manager()->set_sky_box( "sky-box-3" );

	style_lab_ = std::make_unique< graphics::StyleLab >( get_graphics_manager() );
	if ( const auto& style = get_game_main()->get_dev_options().style ) { style_lab_->set_mode_by_name( * style ); }

	const auto layout = make_stage_layout( kind, get_game_main()->get_dev_options().start_viewpoint );
	focus_objects_ = { layout.enemies.size(), layout.hideouts.size(), layout.cans.size(), layout.pickups.size(), layout.ziplines.size() };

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
	if ( kind_ == StageKind::Large && get_game_main()->get_dev_options().is_sun_shadow_enabled ) { add_sun_shadow( layout ); }

	for ( const auto& plan : layout.enemies ) { create_enemy( plan ); }

	auto found = ecs::chase::find_game( * get_entity_manager() );
	ecs::chase::reset( * get_physics_manager(), * found );
}

ChaseScene::~ChaseScene()
{
	for ( std::size_t i = 0; i < focus_objects_.enemies; ++i ) { stop_sound( ( "chasing-" + std::to_string( i ) ).c_str() ); }
	get_graphics_manager()->unset_sky_box();
}

void ChaseScene::load_sounds()
{
	// 追いかけっこの音は、すべてこのステージのために作ったもの（tools/chase_assets/make_chase_assets.py）
	auto* sm = get_sound_manager();

	// 位置のある音は、種類ごとの届き方（media/chase/sound.toml）を付けて読む。鳴らす側は、距離のことを考えなくてよい
	const auto reaches = chase_stage::load_sound_file( chase_stage::SOUND_FILE );
	for ( const auto& w : reaches.warnings ) { debug_log( "[Chase] " + w ); }
	hum_reach_ = reaches.get( "hum" ).silent;
	auto load_3d = [&] ( const char* name, const string_t& file, const char* kind ) { sm->load_3d_sound( name, file.c_str(), reaches.get( kind ) ); };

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
	for ( const char* sound : { "can-kick", "can-hit", "can-roll", "pot-tip", "pot-break", "bottle-break" } ) { load_3d( sound, string_t( "chase-" ) + sound, "object" ); }
	for ( const char* sound : { "sling-pull", "sling-shot", "stone-pick", "zipline", "zipline-grab", "rewind", "cloth", "item-pick", "umbrella-close", "climb", "sling-slack" } ) { sm->load( sound, ( string_t( "chase-" ) + sound ).c_str() ); }
	for ( const char* sound : { "stone-hit", "robot-clang", "switch" } ) { load_3d( sound, string_t( "chase-" ) + sound, "object" ); }
	for ( const char* sound : { "bell", "bell-great" } ) { load_3d( sound, string_t( "chase-" ) + sound, "alarm" ); }
	load_3d( "firework", "chase-rat-firework", "bang" );
	load_3d( "smoke",    "chase-smoke", "object" );

	// 町の仕掛け
	load_3d( "alarm", "chase-alarm", "alarm" ); // 警報（気づかれた所・触れた仕掛けの位置）
	sm->load( "gate-close",  "chase-gate-close" );
	sm->load( "gate-open",   "chase-gate-open" );
	sm->load( "hide-locker", "chase-hide-metal" );  // ゴミ箱・車・トタン板の出入り
	sm->load( "hide-boxes",  "chase-hide-boxes" );  // 段ボールの束の出入り

	// ロボット。敵ごとに別の音として読む（同じ名前だと、2 体目が鳴らしたときに 1 体目の音が切れる）
	load_3d( "neutralize", "chase-robot-down", "object" );
	for ( std::size_t i = 0; i < focus_objects_.enemies; ++i )
	{
		auto load = [&] ( const char* sound, const string_t& file, const char* kind ) { load_3d( ( string_t( sound ) + "-" + std::to_string( i ) ).c_str(), file, kind ); };
		for ( const auto kind : ecs::floor_kind::all )    // 床の素材で変わるので、見えなくても居場所の見当がつく
		{
			for ( const char* foot : { "-1", "-2" } ) { const string_t step = string_t( "step-" ) + ecs::floor_kind::get_name( kind ) + foot; load( step.c_str(), "chase-robot-" + step, "step" ); }
		}
		load( "chasing", "chase-robot-run", "chase" );       // 追ってきている間、敵の位置から鳴り続ける
		load( "hum",     "chase-robot-hum", "hum" );       // 体の動力のうなり。近くにいる間、鳴り続ける
		load( "reach",   "chase-robot-reach", "object" );     // 手が届いて、腕を伸ばす
		load( "aim",     "chase-gun-aim", "aim" );         // 構える : 腕が上がるにつれて高くなり、こちらを向ききると「カチッ」
		load( "unaim",   "chase-gun-lost", "aim" );        // 狙えなくなった : うなりが下がって、力が抜ける
		load( "shot",    "chase-gun-shot", "gun" );
		for ( const char* sound : { "rapid1", "rapid2", "rapid3" } ) { load( sound, "chase-gun-rapid", "gun" ); }    // 連射。順に鳴らして、前の弾の響きを切らない

		// 独り言 : 低い声と高い声の 2 種類を、交互に使う
		const string_t voice = string_t( "chase-voice-" ) + ( i % 2 == 0 ? "a-" : "b-" );
		for ( const char* line : { "calm-1", "calm-2", "what", "where", "lost", "giveup", "mistake" } ) { load( line, voice + line, "talk" ); }
		for ( const char* line : { "comeout", "found", "wait", "escape", "stolen", "fallen", "caught" } )   { load( line, voice + line, "shout" ); }    // 仲間やプレイヤーに向けて叫ぶ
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
	manager->add_system< ecs::PatrolSystem >( phase::PATROL, time, & navmesh_ );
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
	manager->add_system< ecs::EnemySearchSystem >( phase::ENEMY_SEARCH, physics, time, & navmesh_ );
	manager->add_system< ecs::EnemyPursuitSystem >( phase::ENEMY_PURSUIT, physics, time );
	manager->add_system< ecs::SentrySystem >( phase::SENTRY, physics, time );
	manager->add_system< ecs::EnemyFootstepSystem >( phase::ENEMY_FOOTSTEP, time );
	manager->add_system< ecs::EnemyVoiceSystem >( phase::ENEMY_VOICE, time );
	manager->add_system< ecs::EnemyMotorSystem >( phase::ENEMY_MOTOR, hum_reach_ );

	manager->add_system< ecs::FallDamageSystem >( phase::FALL_DAMAGE, time );
	manager->add_system< ecs::HealthTimerSystem >( phase::HEALTH_TIMER, time );
	manager->add_system< ecs::GunSystem >( phase::GUN, physics, time );
	manager->add_system< ecs::HealthSystem >( phase::HEALTH, time );
	manager->add_system< ecs::PlayerSpeedSystem >( phase::PLAYER_SPEED );
	manager->add_system< ecs::CatchSystem >( phase::CATCH, physics, time );
	manager->add_system< ecs::SoundMuffleSystem >( phase::SOUND_MUFFLE, physics, time, get_sound_manager() );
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

void ChaseScene::add_sun_shadow( const chase_stage::Layout& layout )
{
	// 動かない物は配置の箱なので、全部が入る範囲を影の絵に写す
	Vector lower( 1e30f, 0.f, 1e30f ), upper( -1e30f, 0.f, -1e30f );
	for ( const auto& b : layout.blocks )
	{
		if ( ! b.is_visible ) { continue; }
		lower = Vector( ( std::min )( lower.x(), b.rect.min_x ), ( std::min )( lower.y(), b.bottom ), ( std::min )( lower.z(), b.rect.min_z ) );
		upper = Vector( ( std::max )( upper.x(), b.rect.max_x ), ( std::max )( upper.y(), b.top ), ( std::max )( upper.z(), b.rect.max_z ) );
	}
	get_entity_manager()->add_system< core::ecs::SunShadowSystem >( ecs::chase_phase::SUN_SHADOW, get_graphics_manager(), lower, upper );
}

void ChaseScene::update()
{
	Scene::update();

	get_fader()->update();
	get_graphics_manager()->clear_debug_bullet();

	// 音を聞く所は、プレイヤーの目
	set_sound_listener( player_->get_component< TransformComponent >()->transform, player_->get_component< CameraComponent >()->eye_offset );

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
