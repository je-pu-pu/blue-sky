#include "PerceptionSystem.h"

#include <blue_sky/ai/EnemyPerception.h>
#include <blue_sky/ecs/component/SmokeComponent.h>

#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cfloat>

namespace blue_sky::ecs
{

void PerceptionSystem::update()
{
	targets_.clear();
	get_entity_manager()->for_each< PerceivableComponent, TransformComponent >( [ this ] ( core::ecs::EntityId id, const PerceivableComponent& perceivable, const TransformComponent& transform )
	{
		if ( ! perceivable.is_hidden ) { targets_.push_back( { id, transform.transform.get_position(), & perceivable } ); }
	} );

	smokes_.clear();
	get_entity_manager()->for_each< SmokeComponent, TransformComponent >( [ this ] ( core::ecs::EntityId, const SmokeComponent& smoke, const TransformComponent& transform )
	{
		smokes_.push_back( { transform.transform.get_position(), smoke.radius } );
	} );

	for ( auto& i : get_component_list() )
	{
		perceive( i.second );
	}
}

void PerceptionSystem::perceive( ComponentTuple& tuple ) const
{
	using core::math::Vector;

	auto* transform  = std::get< TransformComponent* >( tuple );
	auto* perception = std::get< PerceptionComponent* >( tuple );

	perception->target_visible = false;

	if ( perception->downed )
	{
		return; // 無力化中は何も知覚しない
	}

	const Vector eye     = transform->transform.get_position() + Vector( 0.f, perception->eye_height, 0.f );
	const Vector forward = transform->transform.forward();
	auto* physics = physics_manager_;

	float best_dist = FLT_MAX;
	bool  is_best_minor = true;

	for ( const auto& target : targets_ )
	{
		const auto& perceivable = *target.perceivable;
		const Vector& tpos = target.position;
		const Vector body_position = tpos + perceivable.body_offset;    // 上半身の位置（ずれが 0 なら、足元だけを見る）
		const Vector to = tpos - eye;
		const float dist = to.length();

		// 既に検知した対象より近くなければ採らないので、レイを飛ばさない（優先しない物は、近くてもほかの対象に譲る）
		if ( perceivable.is_minor != is_best_minor ? perceivable.is_minor : dist >= best_dist )
		{
			continue;
		}

		// 点が見えるか : 視界錐の内側 かつ 遮蔽(LOS)なし。対象自身に当たらないよう、ふつうは margin だけ手前で止める
		auto is_visible = [&] ( const Vector& point, const ai::ViewCone& cone, float margin )
		{
			const Vector to_point = point - eye;
			const float length = to_point.length();

			if ( length < 1e-4f || ! ai::is_in_view_cone( eye, forward, cone, point ) ) { return false; }

			// 点まで調べるときは、対象自身の剛体だけを通り抜ける。足元の点は、床に当たらないよう少し上げる
			const Vector los_end = perceivable.is_traced_to_end ? point + Vector( 0.f, 0.1f, 0.f ) : point - to_point * ( margin / length );

			if ( physics && perceivable.is_traced_to_end )
			{
				const auto hit = physics->ray_test_closest( eye, los_end, nullptr, nullptr, [&] ( std::optional< core::ecs::EntityId > id ) { return id != target.id; } );
				if ( hit.hit ) { return false; }
			}
			else if ( physics && physics->ray_test( eye, los_end ) ) { return false; }

			// 煙で視線が遮られるか（聴覚は遮らない）
			return std::none_of( smokes_.begin(), smokes_.end(), [&] ( const Smoke& s ) { return ai::segment_intersects_sphere( eye, los_end, s.center, s.radius ); } );
		};

		// 1. 視覚: 足元か上半身
		ai::ViewCone cone = perception->cone;
		cone.view_distance *= perceivable.visibility;
		bool detected = is_visible( tpos, cone, 0.6f );

		if ( ! detected && perceivable.body_offset.length() > 0.01f )
		{
			detected = is_visible( body_position, cone, 0.35f );
		}

		// 2. 聴覚: 対象が発音中で可聴半径内（向き・遮蔽は無関係）
		if ( ! detected && perceivable.emitting_noise )
		{
			detected = ai::hears_noise( eye, perception->hearing_radius, tpos, perceivable.noise_loudness ); // 聞こえた
		}

		// 最も近い検知対象を採用（視覚・聴覚どちらでも）
		if ( detected )
		{
			best_dist = dist;
			is_best_minor = perceivable.is_minor;
			perception->target_id = target.id;
			perception->target_visible     = true;
			perception->last_seen_position = tpos;
			perception->has_last_seen      = true;
		}
	}
}

} // namespace blue_sky::ecs
