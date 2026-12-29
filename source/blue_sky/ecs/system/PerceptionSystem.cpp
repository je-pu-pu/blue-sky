#include "PerceptionSystem.h"
#include "TargetRegistrySystem.h"
#include "SmokeRegistrySystem.h"

#include <blue_sky/ai/EnemyPerception.h>

#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <cfloat>

namespace blue_sky::ecs
{

void PerceptionSystem::update()
{
	const auto* registry = get_entity_manager()->get_system< TargetRegistrySystem >();

	// 煙（視線を遮る球）。無ければ nullptr（＝遮蔽なし）
	const auto* smoke_registry = get_entity_manager()->get_system< SmokeRegistrySystem >();

	for ( auto& i : get_component_list() )
	{
		perceive( i.second, registry, smoke_registry );
	}
}

void PerceptionSystem::perceive( ComponentTuple& tuple, const TargetRegistrySystem* registry, const SmokeRegistrySystem* smoke_registry ) const
{
	using core::math::Vector;

	auto* transform  = std::get< TransformComponent* >( tuple );
	auto* perception = std::get< PerceptionComponent* >( tuple );

	perception->target_visible = false;

	if ( perception->downed )
	{
		return; // 無力化中は何も知覚しない
	}

	if ( ! registry )
	{
		return;
	}

	const Vector eye     = transform->transform.get_position() + Vector( 0.f, perception->eye_height, 0.f );
	const Vector forward = transform->transform.forward();
	auto* physics = physics_manager_;

	float best_dist = FLT_MAX;

	for ( const auto& target : registry->targets() )
	{
		const Vector& tpos = target.position;
		const Vector to = tpos - eye;
		const float dist = to.length();

		// 既に検知した対象より近くなければ採らないので、レイを飛ばさない
		if ( dist >= best_dist )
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
			const Vector los_end = target.is_traced_to_end ? point + Vector( 0.f, 0.1f, 0.f ) : point - to_point * ( margin / length );

			if ( physics && target.is_traced_to_end )
			{
				const auto hit = physics->ray_test_closest( eye, los_end, nullptr, nullptr, [&] ( std::optional< core::ecs::EntityId > id ) { return id != target.id; } );
				if ( hit.hit ) { return false; }
			}
			else if ( physics && physics->ray_test( eye, los_end ) ) { return false; }

			// 煙で視線が遮られるか（聴覚は遮らない）
			if ( smoke_registry )
			{
				for ( const auto& s : smoke_registry->smokes() )
				{
					if ( ai::segment_intersects_sphere( eye, los_end, s.center, s.radius ) ) { return false; }
				}
			}

			return true;
		};

		// 1. 視覚: 足元か上半身
		ai::ViewCone cone = perception->cone;
		cone.view_distance *= target.visibility;
		bool detected = is_visible( tpos, cone, 0.6f );

		if ( ! detected && ( target.body_position - tpos ).length() > 0.01f )
		{
			detected = is_visible( target.body_position, cone, 0.35f );
		}

		// 2. 聴覚: 対象が発音中で可聴半径内（向き・遮蔽は無関係）
		if ( ! detected && target.emitting_noise )
		{
			detected = ai::hears_noise( eye, perception->hearing_radius, tpos, target.noise_loudness ); // 聞こえた
		}

		// 最も近い検知対象を採用（視覚・聴覚どちらでも）
		if ( detected )
		{
			best_dist = dist;
			perception->target_visible     = true;
			perception->last_seen_position = tpos;
			perception->has_last_seen      = true;
		}
	}
}

} // namespace blue_sky::ecs
