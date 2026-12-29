#pragma once

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>
#include <blue_sky/ecs/component/PickupComponent.h>

namespace blue_sky { struct GameObjectContext; }

namespace blue_sky::ecs
{

/**
 * 一定の速さで向きを変え続ける物（SpinComponent）を回す（以前の Medal::update）
 */
class SpinSystem : public core::ecs::System< SpinComponent, core::ecs::TransformComponent >
{
private:
	const GameObjectContext*	context_;	///< 時間

public:
	explicit SpinSystem( const GameObjectContext* context ) : context_( context ) { }

	/// 向きを進める（毎フレーム）
	void update() override;
};

} // namespace blue_sky::ecs
