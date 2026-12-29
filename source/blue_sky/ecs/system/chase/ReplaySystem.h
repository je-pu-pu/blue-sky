#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::ecs
{

/**
 * 捕まった後に見せ直す、気づかれた瞬間の、自分の姿
 *
 * 見られたなら敵の目から、聞かれた・触れたなら上から見る（視点は PlayerViewSystem、印は ChaseHudSystem）
 */
class ReplaySystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	void update() override;

}; // class ReplaySystem

} // namespace blue_sky::ecs
