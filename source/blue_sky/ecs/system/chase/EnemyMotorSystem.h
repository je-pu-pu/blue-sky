#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::ecs
{

/**
 * 敵の体から鳴り続ける音 : 動力のうなり（近くにいる間）と、追ってくる音の大きさ
 *
 * 見えない所や後ろの敵にも、音で気づけるようにする。スイッチを切られた敵は、静かになる
 */
class EnemyMotorSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	void update() override;

}; // class EnemyMotorSystem

} // namespace blue_sky::ecs
