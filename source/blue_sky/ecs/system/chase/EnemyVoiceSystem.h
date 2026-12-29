#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 敵の言葉 : 気づいた・見失った・あきらめたときの声と、間を空けた独り言。追っている間の音も鳴らす
 *
 * 「見つけた！」の声は、もう 1 体にも伝わり、警報を鳴らす
 */
class EnemyVoiceSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit EnemyVoiceSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	void update_enemy( chase::Game& game, chase::Enemy& enemy ) const;    ///< 警戒の状態が変わったとき
	void talk( chase::Game& game, chase::Enemy& enemy ) const;    ///< 状態に合わせた独り言。言葉の位置を敵に合わせる

	const core::TimeManager* time_manager_;

}; // class EnemyVoiceSystem

} // namespace blue_sky::ecs
