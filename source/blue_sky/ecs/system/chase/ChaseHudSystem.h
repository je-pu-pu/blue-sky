#pragma once

#include <blue_sky/ecs/chase/ChaseGame.h>

#include <core/ecs/System.h>
#include <functional>
#include <vector>

namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky::ecs
{

/**
 * 画面に重ねる物を描く : 隠れ場所の覆い・双眼鏡・道具の欄・文・終わりの演出・けが・傘
 */
class ChaseHudSystem : public core::ecs::System< ChaseStageComponent, ChaseRunComponent >
{
public:
	explicit ChaseHudSystem( graphics::GraphicsManager* graphics_manager ) : graphics_manager_( graphics_manager ) { }

	bool is_render_system() const override { return true; }
	void update() override;

private:
	void draw_hiding_view( chase::Game& game ) const;
	void draw_tool_panel( chase::Game& game );
	string_t get_text( const chase::Game& game ) const;
	void draw_run_end( chase::Game& game );
	void draw_replay( const chase::Game& game ) const;		///< 気づかれた瞬間の見せ直し（ロボットの目の画・音の輪）
	void draw_wind( const chase::Game& game ) const;			///< 細い渡り道に吹く風の筋（吹いてくる向きが、押される前に分かる）
	void draw_focus_lines( const chase::Game& game ) const;		///< パチンコで狙う間の集中線（漫画の表現）
	void draw_damage( const chase::Game& game ) const;    ///< 撃たれた・落ちた・体力が少ないとき、画面が赤くなる
	void draw_over( std::function< void() > draw );    ///< imgui の覆いの上に描く

	graphics::GraphicsManager* graphics_manager_;
	std::vector< std::function< void() > > draws_over_;    ///< 文を描く処理（imgui が描くときに呼ぶので、フレームの間だけ持つ。中身は毎フレーム作り直す）

}; // class ChaseHudSystem

} // namespace blue_sky::ecs
