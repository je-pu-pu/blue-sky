#include "ChaseScene.h"
#include "ChaseSceneParts.h"
#include "NavMeshBoxes.h"

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/chase/RobotLook.h>
#include <blue_sky/ecs/component/AlertComponent.h>
#include <blue_sky/ecs/component/chase/BalanceComponent.h>
#include <blue_sky/ecs/component/chase/ChaseInputComponent.h>
#include <blue_sky/ecs/component/chase/ClimbComponent.h>
#include <blue_sky/ecs/component/chase/FocusComponent.h>
#include <blue_sky/ecs/component/chase/FootingComponent.h>
#include <blue_sky/ecs/component/chase/GlowComponent.h>
#include <blue_sky/ecs/component/chase/GunComponent.h>
#include <blue_sky/ecs/component/chase/HealthComponent.h>
#include <blue_sky/ecs/component/chase/HeldItemComponent.h>
#include <blue_sky/ecs/component/chase/HideoutPartComponent.h>
#include <blue_sky/ecs/component/chase/HidingComponent.h>
#include <blue_sky/ecs/component/chase/PostureComponent.h>
#include <blue_sky/ecs/component/chase/PursuitComponent.h>
#include <blue_sky/ecs/component/chase/RideComponent.h>
#include <blue_sky/ecs/component/chase/RobotBodyComponent.h>
#include <blue_sky/ecs/component/chase/SentryComponent.h>
#include <blue_sky/ecs/component/chase/SwayComponent.h>
#include <blue_sky/ecs/component/chase/ThrowAimComponent.h>
#include <blue_sky/ecs/component/chase/ThrownItemComponent.h>
#include <blue_sky/ecs/component/chase/ToolComponent.h>
#include <blue_sky/ecs/component/chase/TrailComponent.h>
#include <blue_sky/ecs/component/chase/ViewMoveComponent.h>
#include <blue_sky/ecs/component/chase/VoiceComponent.h>
#include <blue_sky/ecs/component/FpsPlayerComponent.h>
#include <blue_sky/ecs/component/HaloComponent.h>
#include <blue_sky/ecs/component/PatrolComponent.h>
#include <blue_sky/ecs/component/PerceivableComponent.h>
#include <blue_sky/ecs/component/PerceptionComponent.h>
#include <blue_sky/ecs/component/SmokeComponent.h>
#include <blue_sky/ecs/component/SoundComponent.h>
#include <blue_sky/ecs/component/StyleForegroundComponent.h>
#include <blue_sky/ecs/system/chase/BalanceSystem.h>
#include <blue_sky/ecs/system/chase/GateSystem.h>
#include <blue_sky/ecs/system/chase/RobotBodySystem.h>
#include <blue_sky/GameMain.h>
#include <blue_sky/graphics/GraphicsManager.h>
#include <blue_sky/Input.h>

#include <core/ecs/component/CameraComponent.h>
#include <core/ecs/component/ModelComponent.h>
#include <core/ecs/component/RenderComponent.h>
#include <core/ecs/component/RigidBodyComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>
#include <core/sound/Sound.h>

#include <algorithm>
#include <cmath>

// 追いかけっこの組み立て : プレイヤー・道具・地面・建物・門・敵・歩ける面と、箱を作る関数
namespace blue_sky
{

namespace
{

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
	case Paint::WallTrim:  return { "concrete", "concrete", 2.0f, 0.f, 0.50f, core::Color( 0.66f, 0.64f, 0.60f, 1.f ) };
	case Paint::Center:    return { "plaster",  "roof",     3.0f, 0.f, 0.45f, core::Color( 1.05f, 0.98f, 0.82f, 1.f ) };
	case Paint::NorthEast: return { wall,       "roof",     tile, fit, 0.45f, core::Color( 1.05f, 0.72f, 0.56f, 1.f ) };
	case Paint::SouthEast: return { wall,       "roof",     tile, fit, 0.45f, core::Color( 0.90f, 0.80f, 0.90f, 1.f ) };
	case Paint::SouthWest: return { wall,       "roof",     tile, fit, 0.45f, core::Color( 0.78f, 0.88f, 0.70f, 1.f ) };
	case Paint::NorthWest: return { wall,       "roof",     tile, fit, 0.45f, core::Color( 0.74f, 0.88f, 0.98f, 1.f ) };
	case Paint::OutsideWarm: return { wall,     "roof",     tile, fit, 0.45f, core::Color( 0.72f, 0.62f, 0.55f, 1.f ) };
	case Paint::OutsideCool: return { wall,     "roof",     tile, fit, 0.45f, core::Color( 0.56f, 0.62f, 0.68f, 1.f ) };
	case Paint::OutsidePale: return { wall,     "roof",     tile, fit, 0.45f, core::Color( 0.80f, 0.79f, 0.74f, 1.f ) };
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

} // namespace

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
	player_->add_component< ecs::FocusComponent >()->glow.assign( focus_objects_.get_count(), 0.f );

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
	gem->add_component< ShadowCasterComponent >();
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
			e->add_component< ShadowCasterComponent >();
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

	// 自分の体は描かず、影も出さない。手に持った物の影で、自分の居る所が分かる（傘で降りるとき、地面に傘の影が見える）
	for ( const auto id : { held->firework, held->smoke, held->slingshot, held->stone, held->umbrella_shaft, held->umbrella_canopy } )
	{
		get_entity_manager()->find( id )->add_component< ShadowCasterComponent >();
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
		box.entity->add_component< ShadowCasterComponent >()->is_static = b.paint != chase_stage::Paint::Hideout;    // 隠れ場所は、中に入ると外側を消す

		for ( std::size_t i = 0; i < layout.hideouts.size() && b.paint == chase_stage::Paint::Hideout; ++i )
		{
			if ( layout.hideouts[ i ].rect.contains( center.x(), center.z(), 0.05f ) && std::abs( b.bottom - layout.hideouts[ i ].floor ) < 2.5f )
			{
				set_glow( * box.entity, focus_objects_.hideout( i ), box.shader, box.color );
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
		get_entity_manager()->find( stage_->gate_doors.back() )->add_component< ShadowCasterComponent >();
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
		get_entity_manager()->find( stage_->beam_ids.back() )->add_component< ShadowCasterComponent >();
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

	e->add_component< ShadowCasterComponent >();
	for ( const auto& part : body->parts ) { get_entity_manager()->find( part.entity_id )->add_component< ShadowCasterComponent >(); }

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

	navmesh_.set_off_mesh_links( links );
	navmesh_.build( boxes.get_vertices().data(), boxes.get_vertex_count(), boxes.get_triangles().data(), boxes.get_triangle_count(), config );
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
	shader->set_float( "weather", paint == chase_stage::Paint::OuterWall ? 1.f : 0.f );    // 100m 続く壁なので、模様の繰り返しを崩す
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
	e->add_component< ShadowCasterComponent >()->is_static = true;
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
	entity.get_component< ModelComponent >()->model = cloned_resources_.add( model );
	return cloned_resources_.add( shader );
}

void ChaseScene::set_glow( core::ecs::Entity& entity, std::size_t object, core::graphics::ShaderHandle shader, const core::Color& color )
{
	auto* glow = entity.add_component< ecs::GlowComponent >();
	glow->object = object;
	glow->shader = shader;
	glow->color = color;
}

} // namespace blue_sky
