#pragma once

#include <core/ecs/System.h>
#include <blue_sky/ecs/component/ContactCacheComponent.h>

namespace blue_sky { struct GameObjectContext; }

namespace blue_sky::ecs
{

/**
 * 最近触れた物体の覚え（ContactCacheComponent）を、経った時間だけ減らし、切れたら忘れる
 *
 * 以前は Ladder::update・BaseSwitch::update が自分の TimedCache を減らしていた。
 * 当たりを調べる前に動かす（system_phase::CONTACT_CACHE）
 */
class ContactCacheSystem : public core::ecs::System< ContactCacheComponent >
{
private:
	const GameObjectContext*	context_;	///< 時間

public:
	explicit ContactCacheSystem( const GameObjectContext* context ) : context_( context ) { }

	/// 覚えを減らす（毎フレーム）
	void update() override;
};

} // namespace blue_sky::ecs
