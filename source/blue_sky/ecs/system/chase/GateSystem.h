#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 門の扉 : 警報で閉じ、しばらくすると開く
 *
 * 当たりは、決まった瞬間に付く・消える（下りてくる見た目は StageVisualSystem）
 */
class GateSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit GateSystem( const core::TimeManager* time_manager ) : time_manager_( time_manager ) { }

	void update() override;

private:
	void move_doors( chase::Game& game ) const;    ///< 頼まれた通りに、扉を閉じる・開ける

	const core::TimeManager* time_manager_;

}; // class GateSystem

} // namespace blue_sky::ecs
