#include "ParticleEffectSystem.h"

#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/graphics/GraphicsManager.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>
#include <core/TimeManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

namespace
{

float dot( const Vector& a, const Vector& b ) { return a.x() * b.x() + a.y() * b.y() + a.z() * b.z(); }

} // namespace

ParticleEffectSystem::ParticleEffectSystem( const core::TimeManager* time_manager, const core::physics::PhysicsManager* physics_manager, graphics::GraphicsManager* graphics_manager )
	: time_manager_( time_manager )
	, physics_manager_( physics_manager )
	, graphics_manager_( graphics_manager )
{

}

Vector ParticleEffectSystem::get_to_sun() const
{
	if ( ! graphics_manager_ ) { return Vector( 0.f, 1.f, 0.f ); }

	const Vector light = graphics_manager_->get_frame_render_data()->data().light;
	return light * ( -1.f / ( std::max )( 0.001f, light.length() ) );
}

core::ecs::EntityId ParticleEffectSystem::emit( const effect::ParticleEffectSetting& setting, const Vector& center, const core::physics::RigidBody* ignore )
{
	auto* entity = get_entity_manager()->create_entity();
	const auto id = static_cast< core::ecs::EntityId >( entity->get_id() );
	auto* e = entity->add_component< ParticleEffectComponent >();
	e->setting   = & setting;
	e->center    = center;
	e->particles = effect::make_particles( setting, ++seed_ );
	e->radius    = 0.1f;

	const Vector to_sun = get_to_sun();
	for ( auto& p : e->particles )
	{
		if ( physics_manager_ && setting.is_blocked )
		{
			// 壁の向こうへは広がらない。壁に当たる手前で止める
			const float length = ( std::max )( 0.001f, p.offset.length() );
			const Vector n = p.offset * ( 1.f / length );
			const auto hit = physics_manager_->ray_test_closest( center, center + n * ( length + p.size * 0.4f ), ignore );
			if ( hit.hit ) { p.offset = n * std::clamp( ( hit.point - center ).length() - p.size * 0.4f, 0.f, length ); }
		}

		if ( physics_manager_ && setting.is_shaded )
		{
			// 建物の陰か、日なたか。境目がくっきり出ないよう、少しずらした 3 か所で調べる
			p.sun = 0.f;
			for ( float shift : { -0.4f, 0.f, 0.4f } )
			{
				const Vector from = center + p.offset + Vector( shift * p.size, 0.2f * p.size, shift * p.size );
				if ( ! physics_manager_->ray_test_closest( from, from + to_sun * 40.f, ignore ).hit ) { p.sun += 1.f / 3.f; }
			}
		}

		e->radius = ( std::max )( e->radius, p.offset.length() * 0.8f );
	}
	return id;
}

void ParticleEffectSystem::stop( core::ecs::EntityId id, float time )
{
	auto* entity = get_entity_manager()->find( id );
	auto* e = entity ? entity->get_component< ParticleEffectComponent >() : nullptr;
	if ( e && e->fade_time <= 0.f ) { e->fade_time = ( std::max )( 0.001f, time ); }
}

void ParticleEffectSystem::update()
{
	advance( time_manager_->get_delta_time() );
}

void ParticleEffectSystem::advance( float dt )
{
	// 一覧を回している間は Entity を消せないので、番号を控えて後で消す
	std::vector< core::ecs::EntityId > finished;
	for ( auto& i : get_component_list() )
	{
		auto* e = std::get< ParticleEffectComponent* >( i.second );
		e->age += dt;
		if ( e->fade_time > 0.f ) { e->fade -= dt / e->fade_time; }
		if ( e->fade <= 0.f || e->age >= effect::get_duration( *e->setting ) ) { finished.push_back( i.first ); }
	}
	for ( const auto id : finished ) { get_entity_manager()->destroy_entity( id ); }
}

void ParticleEffectSystem::render()
{
	if ( ! graphics_manager_ || get_component_list().empty() ) { return; }

	auto* shader = graphics_manager_->get_shader( "particle_effect" );
	auto* depth  = graphics_manager_->get_depth_texture();
	if ( ! shader || ! depth ) { return; }

	// 目の右・上・前
	const auto eye_to_world = graphics_manager_->get_frame_render_data()->data().view.inverse();
	const Vector right   = Vector( 1.f, 0.f, 0.f, 0.f ) * eye_to_world;
	const Vector up      = Vector( 0.f, 1.f, 0.f, 0.f ) * eye_to_world;
	const Vector forward = Vector( 0.f, 0.f, 1.f, 0.f ) * eye_to_world;

	const Vector to_sun = get_to_sun();
	const float sun_x = dot( to_sun, right ), sun_y = dot( to_sun, up ), sun_z = dot( to_sun, forward );

	// 効果が重なっても正しく見えるよう、全部の効果の粒をまとめて、奥から順に並べる
	struct Item { float depth; effect::ParticleState state; const effect::Particle* particle; const ParticleEffectComponent* effect; };
	std::vector< Item > items;
	for ( auto& i : get_component_list() )
	{
		const auto* e = std::get< ParticleEffectComponent* >( i.second );
		for ( const auto& p : e->particles )
		{
			auto state = effect::get_state( *e->setting, p, e->age );
			state.alpha *= e->fade;
			if ( state.alpha > 0.004f ) { items.push_back( { dot( e->center + state.offset, forward ), state, & p, e } ); }
		}
	}
	if ( items.empty() ) { return; }
	std::sort( items.begin(), items.end(), [] ( const Item& a, const Item& b ) { return a.depth > b.depth; } );

	if ( vertex_capacity_ < items.size() * 6 )
	{
		vertex_capacity_ = ( std::max )( items.size() * 6, vertex_capacity_ * 2 );
		vertex_buffer_ = graphics_manager_->create_dynamic_vertex_buffer( sizeof( Vertex ), vertex_capacity_ );
	}

	shader->set_texture_at( depth->get_multi_sample_count() > 1 ? 2 : 1, depth );

	// 深度を読むので、描いている間だけ描画先から深度を外す
	graphics_manager_->set_default_render_target( false );
	graphics_manager_->set_input_layout( "sprite" );
	graphics_manager_->set_primitive_topology( core::graphics::PrimitiveTopology::TRIANGLE_LIST );

	// 同じ種類の効果が続く間を、1 回で描く
	std::vector< Vertex > vertices;
	for ( std::size_t begin = 0; begin < items.size(); )
	{
		const auto& setting = *items[ begin ].effect->setting;
		std::size_t end = begin;
		vertices.clear();
		for ( ; end < items.size() && items[ end ].effect->setting == & setting; ++end )
		{
			const auto& p = *items[ end ].particle;
			const auto& s = items[ end ].state;
			const auto& e = *items[ end ].effect;
			const Vector center = e.center + s.offset;
			const float c = std::cos( s.angle ), n = std::sin( s.angle );
			const Vector axis_x = ( right * c + up * n ) * s.size;
			const Vector axis_y = ( up * c - right * n ) * s.size;

			float r = 0.6f, g = 0.6f, b = 0.6f;
			if ( setting.is_shaded )
			{
				// 日の向きを絵の向きに直し、右・上・左から当てた明るさを混ぜる。正面（背後）からの分は、3 つを同じだけ混ぜる
				const float x = ( sun_x * c + sun_y * n ) * ( p.is_flipped ? -1.f : 1.f );
				const float y = sun_y * c - sun_x * n;
				const float flat  = 0.45f * ( sun_z * sun_z + ( y < 0.f ? y * y : 0.f ) );
				const float power = p.sun * ( 0.60f + 0.40f * std::clamp( dot( s.offset, to_sun ) / e.radius, -1.f, 1.f ) );    // 日の来る側ほど明るい
				r = ( flat + ( x > 0.f ? x * x : 0.f ) ) * power;
				g = ( flat + ( y > 0.f ? y * y : 0.f ) ) * power;
				b = ( flat + ( x < 0.f ? x * x : 0.f ) ) * power;
			}

			auto add = [&] ( float cx, float cy )
			{
				const Vector v = center + axis_x * cx + axis_y * cy;
				const float tu = ( ( p.is_flipped ? -cx : cx ) * 0.5f + 0.5f + static_cast< float >( p.tile % setting.columns ) ) / setting.columns;
				const float tv = ( 0.5f - cy * 0.5f + static_cast< float >( p.tile / setting.columns ) ) / setting.rows;
				vertices.push_back( { v.x(), v.y(), v.z(), tu, tv, r, g, b, s.alpha } );
			};
			add( -1.f, 1.f ); add( 1.f, 1.f ); add( -1.f, -1.f );
			add( -1.f, -1.f ); add( 1.f, 1.f ); add( 1.f, -1.f );
		}
		begin = end;

		auto* texture = graphics_manager_->load_texture( setting.texture.c_str() );
		if ( ! texture ) { continue; }    // 理由は読む側がログに残す

		vertex_buffer_->update( vertices.data(), vertices.size() );
		shader->set_texture_at( 0, texture );
		shader->set_color( "sun",   setting.sun_color );
		shader->set_color( "shade", setting.shade_color );
		shader->set_float( "softness", setting.softness );
		shader->set_float( "near", setting.near_fade );
		shader->update();
		graphics_manager_->render_technique( "particle_effect", [&] { shader->bind(); vertex_buffer_->draw( vertices.size() ); } );
	}

	graphics_manager_->set_default_render_target( true );
}

} // namespace blue_sky::ecs
