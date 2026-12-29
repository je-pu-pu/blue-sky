#pragma once

#include <blue_sky/type.h>

#include <functional>


namespace core::sound { class SoundManager; }
namespace core::physics { class PhysicsManager; }

namespace blue_sky
{

/**
 * ゲームのオブジェクトが使うもの（物理の世界・音・シーンの経過時間）
 *
 * 組み立ての根（GameMain）が作り、ObjectFactory に渡す（ObjectFactory が、作る System のコンストラクタに渡す）。
 * 以前は GameObject が GameMain のシングルトンから直接取っていて、テストで差し替えられなかった（設計上の問題 B28）。
 * 段階 6 で GameObject・ActiveObject・ActiveObjectManager を消した。ActiveObject を知らない（物理の世界の型を前方宣言するだけ）
 */
struct GameObjectContext
{
	const core::physics::PhysicsManager*	physics = nullptr;		///< 物理（当たりの問い合わせに使う。以前は Bullet の世界そのものを渡し、その後は本編だけの ActiveObjectPhysics）
	core::sound::SoundManager*				sound_manager = nullptr;	///< 音
	std::function< float_t() >				scene_elapsed_time;		///< 今のシーンが始まってからの秒数
	std::function< float_t() >				delta_time;				///< 前のフレームからの秒数（以前は core::Service の TimeManager から取っていた）

	float_t get_scene_elapsed_time() const { return scene_elapsed_time ? scene_elapsed_time() : 0.f; }	///< 関数が無ければ 0（テスト）
	float_t get_delta_time() const { return delta_time ? delta_time() : 0.f; }							///< 同上
};

} // namespace blue_sky
