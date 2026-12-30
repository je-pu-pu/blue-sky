#include "ChaseScene.h"
#include "ChaseSceneParts.h"

#include <blue_sky/chase/ChaseHideoutInterior.h>
#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/chase/BellComponent.h>
#include <blue_sky/ecs/component/chase/ChaseStageComponent.h>
#include <blue_sky/ecs/component/chase/DebrisComponent.h>
#include <blue_sky/ecs/component/chase/GlowComponent.h>
#include <blue_sky/ecs/component/chase/HideoutPartComponent.h>
#include <blue_sky/ecs/component/chase/ItemPoweredComponent.h>
#include <blue_sky/ecs/component/chase/NoisePropComponent.h>
#include <blue_sky/ecs/component/chase/NoisePropSize.h>
#include <blue_sky/ecs/component/chase/SwayComponent.h>
#include <blue_sky/ecs/component/chase/ToolPickupComponent.h>
#include <blue_sky/ecs/component/HaloComponent.h>
#include <blue_sky/ecs/component/PerceivableComponent.h>
#include <blue_sky/ecs/component/SoundComponent.h>
#include <blue_sky/ecs/component/StyleForegroundComponent.h>
#include <blue_sky/ecs/system/chase/BellSystem.h>
#include <blue_sky/GameMain.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/ecs/component/ModelComponent.h>
#include <core/ecs/component/RenderComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/math/Quaternion.h>
#include <core/sound/Sound.h>

#include <algorithm>
#include <cmath>

// 追いかけっこの組み立て : 隠れ場所の中・布・音の鳴る物・置いてあるだけの物・鐘と滑車
namespace blue_sky
{

void ChaseScene::create_cloth( const Vector& center, const Vector& half, chase_stage::Paint paint, chase_stage::Skin skin )
{
	auto* sway = get_entity_manager()->create_entity()->add_component< ecs::SwayComponent >();
	sway->clock = center.x() * 1.37f + center.z() * 2.11f;

	auto add = [&] ( const Vector& part_center, const Vector& part_half )
	{
		auto* entity = spawn_surface_box( part_center, part_half, paint, skin, false, true ).entity;
		entity->add_component< ShadowCasterComponent >();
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
		e->add_component< ShadowCasterComponent >();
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
		set_glow( * can, focus_objects_.can( index ), shader, core::Color::White );
		can->get_component< ecs::GlowComponent >()->bottom = -0.5f;
		stage_->cans.push_back( get_id( can ) );
	}

	// 落ちている道具。遠くからでも気づくよう、ゆっくり明滅する
	for ( const auto& pickup_plan : layout.pickups )
	{
		using Kind = chase_stage::Pickup::Kind;
		const std::size_t index = stage_->pickups.size(), object = focus_objects_.pickup( index );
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
			e->add_component< ShadowCasterComponent >();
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
			set_glow( * e, focus_objects_.none(), shader, core::Color::White );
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
			shard->add_component< ShadowCasterComponent >();
			prop->shards.push_back( get_id( shard ) );
		}
		return prop;
	};
	for ( const auto& p : layout.pots )
	{
		auto* plant = spawn_round_model( "chase-plant", "leaf", Vector( 0.40f, 0.36f, 0.40f ) );
		plant->add_component< ShadowCasterComponent >();
		add_breakable( p, ecs::NoisePropComponent::Kind::Pot, "chase-pot", "pot", 0.10f )->plant_id = get_id( plant );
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
			auto* e = spawn_round_model( model, texture, scale * p.scale );
			e->add_component< ShadowCasterComponent >()->is_static = true;
			auto* transform = e->get_component< TransformComponent >();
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
		bell->add_component< ShadowCasterComponent >();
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
		handle.entity->add_component< ShadowCasterComponent >();
		set_glow( * handle.entity, focus_objects_.zipline( i ), handle.shader, core::Color( 0.95f, 0.55f, 0.12f, 1.f ) );
		stage_->zipline_handles.push_back( get_id( handle.entity ) );
	}
}

} // namespace blue_sky
