#include "ParticleEffectSystem.h"

#include <blue_sky/graphics/GraphicsManager.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>
#include <core/TimeManager.h>

#include <algorithm>

namespace blue_sky::ecs
{

using core::math::Vector;

ParticleEffectSystem::ParticleEffectSystem( const core::TimeManager* time_manager, const core::physics::PhysicsManager* physics_manager, const graphics::GraphicsManager* graphics_manager )
	: time_manager_( time_manager )
	, physics_manager_( physics_manager )
	, graphics_manager_( graphics_manager )
{

}

void ParticleEffectSystem::start( core::ecs::EntityId id, const Vector& center, ParticleEffectComponent& e )
{
	const auto& setting = *e.setting;
	e.particles = effect::make_particles( setting, static_cast< unsigned int >( id ) + 1 );		// Entity の番号は使い回さないので、出すたびに形が変わる

	const Vector to_sun = graphics_manager_ ? graphics_manager_->get_direction_to_sun() : Vector( 0.f, 1.f, 0.f );
	auto is_solid = [&] ( std::optional< core::ecs::EntityId > id ) { return ! id || id != e.ignored_entity; };

	for ( auto& p : e.particles )
	{
		if ( physics_manager_ && setting.is_blocked )
		{
			// 壁の向こうへは広がらない。壁に当たる手前で止める
			const float length = ( std::max )( 0.001f, p.offset.length() );
			const Vector n = p.offset * ( 1.f / length );
			const auto hit = physics_manager_->ray_test_closest( center, center + n * ( length + p.size * 0.4f ), nullptr, nullptr, is_solid );
			if ( hit.hit ) { p.offset = n * std::clamp( ( hit.point - center ).length() - p.size * 0.4f, 0.f, length ); }
		}

		if ( physics_manager_ && setting.is_shaded )
		{
			// 建物の陰か、日なたか。境目がくっきり出ないよう、少しずらした 3 か所で調べる
			p.sun = 0.f;
			for ( float shift : { -0.4f, 0.f, 0.4f } )
			{
				const Vector from = center + p.offset + Vector( shift * p.size, 0.2f * p.size, shift * p.size );
				if ( ! physics_manager_->ray_test_closest( from, from + to_sun * 40.f, nullptr, nullptr, is_solid ).hit ) { p.sun += 1.f / 3.f; }
			}
		}

		e.radius = ( std::max )( e.radius, p.offset.length() * 0.8f );
	}
}

void ParticleEffectSystem::update()
{
	const float dt = time_manager_->get_delta_time();

	// 一覧を回している間は Entity を消せないので、番号を控えて後で消す
	finished_.clear();
	for ( auto& i : get_component_list() )
	{
		auto& e = *std::get< ParticleEffectComponent* >( i.second );
		if ( ! e.setting ) { continue; }
		if ( e.particles.empty() ) { start( i.first, std::get< core::ecs::TransformComponent* >( i.second )->transform.get_position(), e ); }

		e.age += dt;
		if ( e.fade_time > 0.f ) { e.fade -= dt / e.fade_time; }
		if ( e.fade <= 0.f || e.age >= effect::get_duration( *e.setting ) ) { finished_.push_back( i.first ); }
	}
	for ( const auto id : finished_ ) { get_entity_manager()->destroy_entity( id ); }
}

} // namespace blue_sky::ecs
