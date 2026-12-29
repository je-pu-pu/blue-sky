#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>

namespace blue_sky::graphics { class GraphicsManager; }
namespace core { class TimeManager; }

namespace blue_sky::ecs
{

/**
 * 見ている物の表面を、温かく明るくする（輪郭の光は ChaseHudSystem）
 */
class FocusGlowSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	FocusGlowSystem( graphics::GraphicsManager* graphics_manager, const core::TimeManager* time_manager ) : graphics_manager_( graphics_manager ), time_manager_( time_manager ) { }

	void update() override;

private:
	std::size_t get_focused_object( const chase::Game& game ) const;    ///< 見ている物（GlowComponent::object。無ければ glow の数）
	core::Color get_glow_color( const core::Color& base, float glow, float clock ) const;

	graphics::GraphicsManager* graphics_manager_;
	const core::TimeManager* time_manager_;

}; // class FocusGlowSystem

} // namespace blue_sky::ecs
