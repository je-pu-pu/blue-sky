#pragma once

#include "Scene.h"
#include "ChaseStageLayout.h"

#include <GameObject/GameObjectContext.h>

#include <core/ecs/Component.h>
#include <core/graphics/Model.h>
#include <core/graphics/Shader.h>
#include <core/math/Vector.h>
#include <core/nav/NavMesh.h>

#include <memory>
#include <vector>

namespace core::ecs { class Entity; }
namespace blue_sky::ecs { struct ChaseStageComponent; }
namespace blue_sky::graphics { class StyleLab; }

namespace blue_sky
{

/**
 * 追いかけっこ : 路地の密な小さい区画で、品物を盗んで逃げる（enemy_ai_test_chase）
 *
 * シーンがするのは、ステージを組み立てて System を並べるところまで。遊びの進み方は blue_sky/ecs/system/chase の System、
 * 状態は blue_sky/ecs/component/chase のコンポーネントにある。配置は ChaseStageLayout.h。
 */
class ChaseScene : public Scene
{
public:
	static inline const char_t* name = "enemy_ai_test_chase";

	explicit ChaseScene( GameMain& game_main );
	~ChaseScene() override;

	void update() override;
	void render() override;

	void on_function_key_down( int ) override;		///< F6 : 手描き風の表現を順に替える（なし も含む）・F7 : その調整の窓

	bool is_clip_cursor_required() override { return true; }

private:
	/// 複製したモデルとシェーダーを持つ箱
	struct Box
	{
		core::ecs::Entity* entity;
		core::graphics::ShaderHandle shader;
		core::Color color;
	};

	void load_sounds();
	void add_systems();
	void create_player( const chase_stage::Layout& layout );
	void create_tools();							///< 花火の音源・煙・品物・投げた道具
	void create_ground();
	void create_hideout_interiors( const chase_stage::Layout& layout );	///< 隠れ場所の、中から見た形
	void create_figure();							///< 気づかれた瞬間を見せ直すときの、自分の姿
	void create_noise_props( const chase_stage::Layout& layout );	///< 触れると音が鳴る空き缶と植木鉢
	core::ecs::Entity* spawn_round_model( const char* model, const char* texture, const core::math::Vector& scale, core::graphics::ShaderHandle* shader = nullptr );	///< 丸い物（モデルの UV でテクスチャを貼る）
	void create_blocks( const chase_stage::Layout& layout );
	void create_gates( const chase_stage::Layout& layout );
	void create_enemy( const core::math::Vector& start, bool is_sentry );
	void build_navmesh( const chase_stage::Layout& layout );

	Box spawn_box( const core::math::Vector& center, const core::math::Vector& half, const core::Color& color, bool is_solid );
	Box spawn_surface_box( const core::math::Vector& center, const core::math::Vector& half, chase_stage::Paint paint, chase_stage::Skin skin, bool is_solid );    ///< 模様を貼った箱
	void spawn_beam( const chase_stage::Point& from, const chase_stage::Point& to, float width, float thickness, float over, chase_stage::Paint paint );    ///< 2 点を結ぶ、傾いた細長い箱（板・手すり）
	core::graphics::ShaderHandle set_shader( core::ecs::Entity& entity, core::graphics::Shader* shader, const char* model = "box-1x1x1" );    ///< 箱のモデルを複製して、shader で描く
	core::graphics::Shader* clone_painted_shader( const char* side, const char* top ) const;    ///< 1 面に 1 枚の絵を貼るシェーダー
	void set_glow( core::ecs::Entity& entity, std::size_t object, core::graphics::ShaderHandle shader, const core::Color& color );    ///< 働きかけられる物として、見ているときに光らせる

	ecs::ChaseStageComponent* stage_ = nullptr;		///< 配置（持ち主は EntityManager）
	core::ecs::Entity* player_ = nullptr;
	std::unique_ptr< core::nav::NavMesh > navmesh_;
	std::unique_ptr< graphics::StyleLab > style_lab_;	///< 手描き風の表現（切っているときは何もしない）
	GameObjectContext sound_context_;				///< SoundSystem に渡すもの（音だけ）

	std::vector< core::graphics::ModelHandle > cloned_models_;		///< シーンを出るときに解放する
	std::vector< core::graphics::ShaderHandle > cloned_shaders_;
};

} // namespace blue_sky
