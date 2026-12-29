#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 気づかれた瞬間を見せ直すための、記録と再生
 *
 * 遊んでいる間は、自分の視点と敵の様子を記録する。見せ直す間は、敵を記録の位置へ置き、音を頼む
 * （決まりは chase/Replay.h、視点は PlayerViewSystem、光と輪は ChaseHudSystem）
 */
class ReplaySystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit ReplaySystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	void record( chase::Game& game ) const;
	void play( chase::Game& game ) const;

	const core::TimeManager* time_manager_;

}; // class ReplaySystem

} // namespace blue_sky::ecs
