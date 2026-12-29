#include "ObjectUpdater.h"

#include <blue_sky/FrameStageTimer.h>
#include <blue_sky/ecs/SystemPhase.h>

#include <core/ecs/EntityManager.h>

namespace blue_sky
{

namespace phase = ecs::system_phase;

namespace
{

/// 開発用 : 時間を測るときの名前
const char* get_stage_name( int priority )
{
	switch ( priority )
	{
	case phase::PLAYER: return "System : プレイヤー";
	case phase::BALLOON: return "System : 風船";
	case phase::GIRL: return "System : 少女";
	case phase::ROBOT: return "System : 敵";
	case phase::ANIMATION: return "System : アニメーション";
	case phase::TRANSLATION: return "System : 動く床";
	case phase::CONTACT_CACHE: return "System : 触れた物の覚え";
	case phase::SPIN: return "System : 回る物";
	case phase::MOVE_TO_TARGET: return "System : 目標地点へ動かす";
	default: return "System : そのほか";
	}
}

} // namespace

void ObjectUpdater::update_input()
{
	entity_manager_->update( phase::PLAYER_INPUT, phase::PLAYER_INPUT );
}

void ObjectUpdater::update()
{
	entity_manager_->update( phase::LogicFirst, phase::LogicLast, [ this ] ( const core::ecs::BaseSystem& system )
	{
		if ( stage_timer_ )
		{
			stage_timer_->mark( get_stage_name( system.get_priority() ) );
		}
	} );
}

void ObjectUpdater::update_transforms()
{
	entity_manager_->update( phase::PHYSICS_SYNC, phase::PHYSICS_SYNC );
}

void ObjectUpdater::update_player_contact()
{
	entity_manager_->update( phase::PLAYER_CONTACT, phase::PLAYER_CONTACT );
}

void ObjectUpdater::update_contact()
{
	entity_manager_->update( phase::CONTACT, phase::SOUND );
}

void ObjectUpdater::update_held_balloon()
{
	entity_manager_->update( phase::HELD_BALLOON, phase::HELD_BALLOON );
}

} // namespace blue_sky
