#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky { class Input; }

namespace blue_sky::ecs
{

/**
 * 入力を読んで、このフレームの操作（ChaseInputComponent）に書く
 *
 * 終わりの演出の間は、何も操作していないことにする
 */
class ChaseInputSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit ChaseInputSystem( Input* input ) : input_( input ) { }

	void update() override;

private:
	Input* input_;

}; // class ChaseInputSystem

} // namespace blue_sky::ecs
