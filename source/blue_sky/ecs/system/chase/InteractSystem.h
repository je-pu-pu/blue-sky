#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::ecs
{

/**
 * 右クリックで、見ている物に働きかける : 盗む・隠れる・出る・背中のスイッチを押す・運ぶ・下ろす
 */
class InteractSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	void update() override;

private:
	void carry( chase::Game& game ) const;    ///< 運んでいる敵を、体の前へ付いてこさせる
	void drop( chase::Game& game ) const;     ///< 運んでいる敵を、足元の床に下ろす
	void steal( chase::Game& game ) const;
	void pick_can( chase::Game& game ) const;		///< 空き缶を拾う
	void pick_up( chase::Game& game ) const;		///< パチンコの石を拾う
	void grab_zipline( chase::Game& game ) const;
	void leave_hideout( chase::Game& game ) const;
	void press_switch( chase::Enemy& enemy ) const;	///< 背中のスイッチを、手で押す

}; // class InteractSystem

} // namespace blue_sky::ecs
