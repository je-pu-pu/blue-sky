#pragma once

#include <blue_sky/ecs/component/ParticleEffectComponent.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/ecs/System.h>

namespace core { class TimeManager; }
namespace core::physics { class PhysicsManager; }
namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky::ecs
{

/**
 * 粒子の効果（ParticleEffectComponent）の粒を用意し、時間を進め、消えたものを Entity ごと片付ける System
 *
 * 描くのは ParticleEffectRenderSystem
 */
class ParticleEffectSystem : public core::ecs::System< core::ecs::TransformComponent, ParticleEffectComponent >
{
public:
	/// physics_manager・graphics_manager は nullptr でもよい（壁に合わせない・日の向きを真上とする）
	ParticleEffectSystem( const core::TimeManager* time_manager, const core::physics::PhysicsManager* physics_manager, const graphics::GraphicsManager* graphics_manager );

	void update() override;

private:
	/// 粒を決め、壁と建物の陰に合わせる
	void start( core::ecs::EntityId id, const core::math::Vector& center, ParticleEffectComponent& );

	const core::TimeManager* time_manager_;
	const core::physics::PhysicsManager* physics_manager_;
	const graphics::GraphicsManager* graphics_manager_;

	std::vector< core::ecs::EntityId > finished_;    ///< 作業用

}; // class ParticleEffectSystem

} // namespace blue_sky::ecs
