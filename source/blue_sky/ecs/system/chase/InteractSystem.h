#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::ecs
{

/**
 * 右クリックで、見ている物に働きかける : 盗む・隠れる・出る・背後から倒す・運ぶ・下ろす
 */
class InteractSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	void update() override;

private:
	void carry( chase::Game& game ) const;    ///< 運んでいる敵を、体の前へ付いてこさせる
	void steal( chase::Game& game ) const;
	void pick_can( chase::Game& game ) const;		///< 空き缶を拾う
	void leave_hideout( chase::Game& game ) const;
	void neutralize( chase::Enemy& enemy ) const;

}; // class InteractSystem

} // namespace blue_sky::ecs
