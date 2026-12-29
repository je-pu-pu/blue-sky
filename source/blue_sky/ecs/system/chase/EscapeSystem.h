#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::ecs
{

/// 逃げ切ったか : 品物を持って、どれかの門から外へ出たら、1 回が終わる
class EscapeSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	void update() override;
};

} // namespace blue_sky::ecs
