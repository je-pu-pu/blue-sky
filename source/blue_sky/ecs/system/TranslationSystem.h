#pragma once

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>
#include <blue_sky/ecs/component/StaticObjectComponent.h>

namespace blue_sky { struct GameObjectContext; }

namespace blue_sky::ecs
{

/**
 * 周期的に動く物（TranslationComponent）を動かす（以前の TranslationObject::update）
 *
 * やり直したときの位置（SimpleObjectComponent::start_location）を中心に、位相を進めて位置を振り、剛体へ送る。
 */
class TranslationSystem : public core::ecs::System< TranslationComponent, core::ecs::TransformComponent >
{
private:
	const GameObjectContext*	context_;	///< 時間

public:
	explicit TranslationSystem( const GameObjectContext* context ) : context_( context ) { }

	/// 位相を進めて位置を振る（毎フレーム）
	void update() override;
};

} // namespace blue_sky::ecs
