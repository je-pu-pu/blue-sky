#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/chase/NoisePropComponent.h>

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>

namespace core::physics { class PhysicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 触れると音が鳴る物 : 触れたか・転がる・落ちて割れる・音が敵に届く
 *
 * 敵が音の所を調べに来るのは、PerceptionSystem と EnemySenseSystem（音は PerceivableComponent で伝わる）
 */
class NoisePropSystem : public core::ecs::System< NoisePropComponent, core::ecs::TransformComponent, PerceivableComponent >
{
public:
	NoisePropSystem( core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager ) : physics_manager_( physics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	struct Prop
	{
		core::ecs::Entity* entity;
		NoisePropComponent& state;
		core::ecs::TransformComponent& transform;
		PerceivableComponent& perceivable;
	};

	void touch( const chase::Game& game, Prop& prop ) const;		///< プレイヤーの体が触れたら、蹴る・落とす
	void move( chase::Game& game, Prop& prop ) const;				///< 転がる・跳ねる・落ちる
	void break_prop( chase::Game& game, Prop& prop ) const;

	/// 飛んできた物が、このフレームに当たったか（当たった物は、勢いを失って落ちる）
	bool is_struck( const Prop& prop ) const;
	void make_noise( Prop& prop, const char_t* sound, float loudness, float time, float volume ) const;

	core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;

}; // class NoisePropSystem

} // namespace blue_sky::ecs
