#pragma once

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>
#include <blue_sky/ecs/component/GirlComponent.h>

namespace blue_sky { struct GameObjectContext; }

namespace blue_sky::ecs
{

/**
 * 少女（GirlComponent）を動かす（以前の Girl::update）
 *
 * 浮いている間（mode が FLOAT。ステージ・スクリプトのアクション "float" が書く）は、毎フレーム速度を 0 にしてから、
 * 浮く中心にゆらぎの高さのずれを足した所へ上下の速度を向ける
 */
class GirlSystem : public core::ecs::System< GirlComponent, core::ecs::TransformComponent >
{
private:
	const GameObjectContext*	context_;	///< 時間

public:
	explicit GirlSystem( const GameObjectContext* context ) : context_( context ) { }

	/// 浮いている少女を動かす（少女どうしは互いに影響しないので、回す順は決めない）
	void update() override;
};

} // namespace blue_sky::ecs
