#pragma once

#include <blue_sky/stage/StageData.h>

#include <core/ecs/Component.h>

#include <vector>

namespace blue_sky::ecs
{

/**
 * 物体のイベント（スイッチが入った など）で行うステージの動き
 *
 * handlers はステージに書いてある決まり（変わらない）。イベントが起きたら、起こした System がその動きを requests に写し、
 * シーン（GamePlayScene::run_requested_stage_actions）が行って空にする
 */
struct StageActionComponent : public core::ecs::Component
{
	std::vector< stage::EventHandlerDesc >	handlers;	///< どのイベントで何をするか（書いた順）
	std::vector< stage::Action >			requests;	///< まだ行っていない動き（やり直すと捨てる）
};

} // namespace blue_sky::ecs
