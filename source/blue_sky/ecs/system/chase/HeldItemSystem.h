#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>
#include <blue_sky/ecs/component/chase/HeldItemComponent.h>

#include <core/ecs/System.h>

namespace blue_sky::ecs
{

/// 手に持った物の見た目。力がたまるほど、後ろへ引く（視点が決まった後に置く）
class HeldItemSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	void update() override;

private:
	void place_umbrella( chase::Game& game, const HeldItemComponent& held ) const;    ///< 畳んだ傘を手元に、開いた傘を頭の上に置く

}; // class HeldItemSystem

} // namespace blue_sky::ecs
