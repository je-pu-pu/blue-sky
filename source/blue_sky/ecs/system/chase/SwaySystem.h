#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/chase/SwayComponent.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/// 布・段ボールが、プレイヤーに押されて動き、揺れて戻る。布は、ふだんも風で少し揺れる
class SwaySystem : public core::ecs::System< SwayComponent >
{
public:
	explicit SwaySystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	void update_hang( chase::Game& game, SwayComponent& sway, float dt ) const;
	void update_canopy( chase::Game& game, SwayComponent& sway, float dt ) const;
	void update_stack( chase::Game& game, SwayComponent& sway, float dt ) const;

	const core::TimeManager* time_manager_;

}; // class SwaySystem

} // namespace blue_sky::ecs
