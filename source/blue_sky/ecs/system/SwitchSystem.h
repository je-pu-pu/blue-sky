#pragma once

#include <core/ecs/System.h>
#include <blue_sky/ecs/component/SwitchComponent.h>

#include <vector>

namespace blue_sky::ecs
{

/**
 * スイッチ（SwitchComponent）への頼みごと（requests）を行い、状態を変え、ステージの動きを頼む（行うのはシーン）
 *
 * 決まりは以前の BaseSwitch・Switch・AreaSwitch と同じ :
 *   - 切り替え（TOGGLE）は 壊れていれば何もしない。入なら切に、切なら入にして、"turn-off"・"turn-on" のイベントを起こす
 *   - 入にする・切にする・壊す はイベントを起こさない
 *   - 通常のスイッチは、入で "TurnOn" と "switch-on"、切で "TurnOff" と "switch-off"、壊れると "OnOff"（繰り返し）を鳴らす
 *
 * 物体が触れたときに頼むかどうかは、当たりの決まり（ecs::contact_rules）が決める。
 * 当たりの後（system_phase::SWITCH）に動くので、触れたフレームのうちに変わる
 */
class SwitchSystem : public core::ecs::System< SwitchComponent >
{
private:
	using EntityId	= core::ecs::EntityId;
	using State		= SwitchComponent::State;
	using Request	= SwitchComponent::Request;

	std::vector< EntityId >		id_list_;	///< 頼みごとのあるスイッチ（作業用。中身は使い回す）

	void process( core::ecs::Entity& entity, Request request );

	bool turn_on( core::ecs::Entity& entity );
	bool turn_off( core::ecs::Entity& entity );

	/// 通常のスイッチの見た目と音
	void play_feedback( core::ecs::Entity& entity, const char_t* animation, bool loop, const char_t* sound );

	/// イベント（"turn-on"・"turn-off"）で行うステージの動きを、書いた順に StageActionComponent に頼む
	void request_stage_actions( core::ecs::Entity& entity, const char_t* event );

public:
	/// 頼みごとを行う（作った順 = Entity の番号の順）
	void update() override;
};

} // namespace blue_sky::ecs
