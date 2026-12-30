#pragma once

#include "ClonedResources.h"
#include "Scene.h"
#include <blue_sky/chase/ChaseStageLayout.h>
#include <blue_sky/ecs/chase/FocusObjects.h>

#include <GameObject/GameObjectContext.h>

#include <core/ecs/Component.h>
#include <core/graphics/Model.h>
#include <core/graphics/Shader.h>
#include <core/math/Vector.h>
#include <core/nav/NavMesh.h>

#include <memory>
#include <map>
#include <utility>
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
	static inline const char_t* large_name = "enemy_ai_test_chase_large";

	/// ステージの種類。遊びの仕組みは同じで、配置だけが違う（F8 で切り替える）
	enum class StageKind
	{
		Small,    ///< 26m 四方（ChaseStageLayout.h）
		Large,    ///< 100m 四方（ChaseStageLayoutLarge.h）
	};

	explicit ChaseScene( GameMain& game_main, StageKind kind = StageKind::Small );
	~ChaseScene() override;

	void update() override;
	void render() override;

	void on_function_key_down( int ) override;		///< F6 : 手描き風の表現を順に替える（なし も含む）・F7 : その調整の窓・F8 : 26m と 100m のステージを切り替える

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
	void create_tools();							///< 煙・品物・投げて飛ぶ物・手に持った物
	void create_ground( const chase_stage::Layout& layout );
	void create_hideout_interiors( const chase_stage::Layout& layout );	///< 隠れ場所の、中から見た形
	void create_noise_props( const chase_stage::Layout& layout );	///< 触れると音が鳴る空き缶と植木鉢、拾える石
	void add_sun_shadow( const chase_stage::Layout& layout );
	void create_props( const chase_stage::Layout& layout );			///< 置いてあるだけの物
	void create_bells_and_ziplines( const chase_stage::Layout& layout );
	core::ecs::Entity* spawn_round_model( const char* model, const char* texture, const core::math::Vector& scale, core::graphics::ShaderHandle* shader = nullptr );	///< 丸い物（モデルの UV でテクスチャを貼る）
	void create_blocks( const chase_stage::Layout& layout );
	void create_cloth( const core::math::Vector& center, const core::math::Vector& half, chase_stage::Paint paint, chase_stage::Skin skin );	///< 揺れる布（洗濯物・屋台の日よけ）
	void create_gates( const chase_stage::Layout& layout );
	void create_enemy( const chase_stage::EnemyPlan& plan );
	void build_navmesh( const chase_stage::Layout& layout );

	void create_beams( const chase_stage::Layout& layout );			///< 高い所の、細い渡り道

	Box spawn_box( const core::math::Vector& center, const core::math::Vector& half, const core::Color& color, bool is_solid );
	Box spawn_surface_box( const core::math::Vector& center, const core::math::Vector& half, chase_stage::Paint paint, chase_stage::Skin skin, bool is_solid, bool is_shared = false );    ///< 模様を貼った箱。is_shared : 同じ模様の箱でモデルとシェーダーを使い回す（1 つだけ色を変えることはできない）
	void spawn_beam( const chase_stage::Point& from, const chase_stage::Point& to, float width, float thickness, float over, chase_stage::Paint paint, chase_stage::Skin skin = chase_stage::Skin::Auto );    ///< 2 点を結ぶ、傾いた細長い箱（板・手すり）
	core::graphics::ShaderHandle set_shader( core::ecs::Entity& entity, core::graphics::Shader* shader, const char* model = "box-1x1x1" );    ///< 箱のモデルを複製して、shader で描く
	core::graphics::Shader* clone_painted_shader( const char* side, const char* top ) const;    ///< 1 面に 1 枚の絵を貼るシェーダー
	void set_glow( core::ecs::Entity& entity, std::size_t object, core::graphics::ShaderHandle shader, const core::Color& color );    ///< 働きかけられる物として、見ているときに光らせる

	StageKind kind_;
	float hum_reach_ = 0.f;							///< ロボットのうなりが届く距離 (m)。load_sounds で決まる
	ecs::chase::FocusObjects focus_objects_;		///< 働きかけられる物の通し番号
	std::map< std::pair< chase_stage::Paint, chase_stage::Skin >, core::graphics::ModelHandle > shared_models_;		///< 模様ごとに使い回すモデル

	ecs::ChaseStageComponent* stage_ = nullptr;		///< 配置（持ち主は EntityManager）
	core::ecs::Entity* player_ = nullptr;
	core::nav::NavMesh navmesh_;		///< 敵が歩ける面。System に渡すので、System を足す前からある（中身は build_navmesh で作る）
	std::unique_ptr< graphics::StyleLab > style_lab_;	///< 手描き風の表現（切っているときは何もしない）
	GameObjectContext sound_context_;				///< SoundSystem に渡すもの（音だけ）

	ClonedResources cloned_resources_{ get_graphics_manager() };		///< 複製したモデルとシェーダー（シーンを出るときに解放する）
};

} // namespace blue_sky
