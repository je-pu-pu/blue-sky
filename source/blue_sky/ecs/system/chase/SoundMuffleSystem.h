#pragma once

#include <blue_sky/ecs/component/SoundComponent.h>

#include <core/ecs/System.h>
#include <core/math/Vector.h>

namespace core { class TimeManager; }
namespace core::sound { class SoundManager; }
namespace core::physics { class PhysicsManager; }

namespace blue_sky::ecs
{

namespace chase { struct Game; }

/**
 * 障害物の向こうで鳴る音を、こもらせる
 *
 * 耳から音源へレイを飛ばし、さえぎられた割合を SoundComponent に書く（音に当てるのは SoundSystem）。
 * 低い物の陰なら少しだけ、壁や建物の向こうなら大きくこもる
 */
class SoundMuffleSystem : public core::ecs::System< SoundComponent >
{
public:
	SoundMuffleSystem( const core::physics::PhysicsManager* physics_manager, const core::TimeManager* time_manager, const core::sound::SoundManager* sound_manager = nullptr )
		: physics_manager_( physics_manager ), time_manager_( time_manager ), sound_manager_( sound_manager ) { }

	void update() override;

private:
	const core::physics::PhysicsManager* physics_manager_;
	const core::TimeManager* time_manager_;
	const core::sound::SoundManager* sound_manager_;	///< 音がどこまで届くかを引く（無ければ、既定の距離まで調べる）

	float get_blocked_rate( const chase::Game& game, const core::math::Vector& position, const string_t& name ) const;

}; // class SoundMuffleSystem

} // namespace blue_sky::ecs
