#pragma once

#include <core/ecs/Component.h>
#include <core/type.h>

#include <vector>

namespace blue_sky::ecs
{

/**
 * 音を出す物体の、音の頼みごと
 *
 * 鳴らしたい側（敵・プレイヤー・スイッチ・当たりの決まりなど）は requests に足すだけで、鳴らすのは SoundSystem。
 * 音を出す種類の物体に付ける（付いていない物体の頼みは、sound_request:: が捨てる）
 */
struct SoundComponent : public core::ecs::Component
{
	enum class Action
	{
		PLAY,			///< 物体の位置で鳴らす
		STOP,			///< 止める（音は物体ごとではなく名前ごとに 1 つ）
		FADE_OUT,		///< だんだん小さくする
	};

	struct Request
	{
		Action		action = Action::PLAY;
		string_t	name;
		bool		loop = false;		///< 繰り返すか
		bool		force = true;		///< 鳴っていても初めから鳴らし直すか（false なら、鳴っている間は何もしない）
	};

	std::vector< Request >	requests;	///< まだ行っていない頼みごと（足した順に行う。やり直すと捨てる）
};

} // namespace blue_sky::ecs
