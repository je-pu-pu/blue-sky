#pragma once

#include <core/ecs/System.h>
#include <blue_sky/ecs/component/PlayerInputComponent.h>
#include <blue_sky/ecs/component/PlayerControlComponent.h>

namespace blue_sky { struct GameObjectContext; }

namespace blue_sky::ecs
{

struct PlayerObject;

/**
 * プレイヤーへの入力（PlayerInputComponent）から、プレイヤーを操作する（以前の GamePlayScene::update_main のプレイヤーの所）
 *
 * 入力は、シーンが毎フレーム Input から部品に書く（開発用の確かめは決まった入力の並びを、テストは偽の入力を書く）。
 * 操作は PlayerObject の関数を、以前の update_main と同じ順・同じ条件で呼ぶ。
 * カメラの様子と、操作の結果カメラに行うことは PlayerControlComponent でやり取りする
 */
class PlayerInputSystem : public core::ecs::System< PlayerInputComponent, PlayerControlComponent >
{
private:
	const GameObjectContext*	context_;

	void update_player( PlayerObject player, const PlayerInputComponent& input, PlayerControlComponent& control );

public:
	explicit PlayerInputSystem( const GameObjectContext* context ) : context_( context ) { }

	void update() override;
};

} // namespace blue_sky::ecs
