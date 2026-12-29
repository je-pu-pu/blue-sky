#pragma once

#include <blue_sky/ecs/component/ParticleEffectComponent.h>
#include <core/ecs/System.h>
#include <core/graphics/VertexBuffer.h>

#include <memory>

namespace core { class TimeManager; }
namespace core::physics { class PhysicsManager; class RigidBody; }
namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky::ecs
{

/**
 * 粒子の効果（煙・土ぼこりなど）を出す・進める・描く System
 *
 * 使い方 : シーンが add_system で足し、出したい所で emit( 設定, 位置 ) を呼び、ほかの物をすべて描いた後に render() を呼ぶ。
 * 消えた効果の Entity は、この System が片付ける。
 *
 * 描くのは EntityManager::render() からではなく、シーンが呼ぶ : 物との境目をぼかすために画面の深度を読むので、
 * 空なども含めて、ほかの物がすべて描けた後でなければならない
 */
class ParticleEffectSystem : public core::ecs::System< ParticleEffectComponent >
{
public:
	/// graphics_manager・physics_manager は nullptr でもよい（描かない・壁と陰に合わせない）
	ParticleEffectSystem( const core::TimeManager* time_manager, const core::physics::PhysicsManager* physics_manager, graphics::GraphicsManager* graphics_manager );

	/**
	 * 効果を出す
	 *
	 * @param setting 効果の種類。効果が消えるまで残る所（static な定数など）に置く
	 * @param center 効果の中心
	 * @param ignore 壁や陰を調べるときに、無い物として扱う剛体（プレイヤーなど）
	 * @return 出した効果の番号（is_alive・stop に使う）
	 */
	core::ecs::EntityId emit( const effect::ParticleEffectSetting& setting, const core::math::Vector& center, const core::physics::RigidBody* ignore = nullptr );

	/// 途中で消す。time 秒かけて薄れる。もう無ければ何もしない
	void stop( core::ecs::EntityId id, float time );

	void update() override;

	/// 時間を dt 秒進め、消えた効果を片付ける
	void advance( float dt );

	/// すべての効果を、奥の粒から順に描く。ほかの物をすべて描いた後に呼ぶ
	void render();

private:
	/// 板の頂点（入力レイアウト "sprite" と同じ並び）
	struct Vertex { float x, y, z, u, v, r, g, b, a; };

	core::math::Vector get_to_sun() const;

	const core::TimeManager* time_manager_;
	const core::physics::PhysicsManager* physics_manager_;
	graphics::GraphicsManager* graphics_manager_;

	std::unique_ptr< core::graphics::VertexBuffer > vertex_buffer_;
	std::size_t vertex_capacity_ = 0;
	unsigned int seed_ = 0;    ///< 出すたびに形を変える

}; // class ParticleEffectSystem

} // namespace blue_sky::ecs
