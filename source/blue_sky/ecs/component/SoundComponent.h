#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>
#include <core/type.h>

#include <optional>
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
		PLAY,			///< 鳴らす（position が無ければ、物体の位置で）
		MOVE,			///< 鳴っている音の位置を position へ動かし、volume があれば大きさも変える（鳴らし直さない）
		STOP,			///< 止める（音は物体ごとではなく名前ごとに 1 つ）
		FADE_OUT,		///< だんだん小さくする
	};

	struct Request
	{
		Action		action = Action::PLAY;
		string_t	name;
		bool		loop = false;		///< 繰り返すか
		bool		force = true;		///< 鳴っていても初めから鳴らし直すか（false なら、鳴っている間は何もしない）

		std::optional< core::math::Vector >	position;	///< 鳴らす位置（銃口・頭の高さ・物が落ちた所 など）
		std::optional< float >				volume;		///< 音の大きさ (0..1)。無ければ変えない
	};

	/// 鳴っている音の、障害物でのこもり。SoundMuffleSystem が決め、SoundSystem が音に当てて、鳴り終わったら消す
	struct Muffle
	{
		string_t			name;
		core::math::Vector	position;			///< 鳴っている位置
		float				amount = 0.f;		///< こもり (0..1)
		float				goal = 0.f;			///< 近づけていく値
		float				check_timer = 0.f;	///< 次に障害物を調べるまでの時間 (s)
	};

	std::vector< Muffle >	muffles;	///< 障害物を調べるシーン（追いかけっこ）だけで使う
	std::vector< Request >	requests;	///< まだ行っていない頼みごと（足した順に行う。やり直すと捨てる）
};

} // namespace blue_sky::ecs
