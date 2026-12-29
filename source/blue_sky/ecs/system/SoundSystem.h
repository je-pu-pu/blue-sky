#pragma once

#include <core/ecs/System.h>
#include <blue_sky/ecs/component/SoundComponent.h>

#include <vector>

namespace blue_sky { struct GameObjectContext; }

namespace blue_sky::ecs
{

/**
 * 音の頼みごと（SoundComponent::requests）を行う。物体の種類は知らない
 *
 * ほかの System の後に動くので、同じフレームに頼まれた音はそのフレームで鳴る
 */
class SoundSystem : public core::ecs::System< SoundComponent >
{
private:
	const GameObjectContext*			context_;	///< 音
	std::vector< core::ecs::EntityId >	id_list_;	///< 頼みごとのある物体（作業用。中身は使い回す）

public:
	explicit SoundSystem( const GameObjectContext* context ) : context_( context ) { }

	/// 作った順（Entity の番号の順）に、物体ごとに頼まれた順で行う
	void update() override;
};

} // namespace blue_sky::ecs
