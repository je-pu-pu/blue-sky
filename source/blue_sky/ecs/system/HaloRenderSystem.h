#pragma once

#include <blue_sky/ecs/component/HaloComponent.h>

#include <core/ecs/System.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/graphics/VertexBuffer.h>

#include <memory>
#include <vector>

namespace core { class TimeManager; }
namespace blue_sky::graphics { class GraphicsManager; }

namespace blue_sky::ecs
{

/// 光のにじみを描く板の頂点（入力レイアウト "sprite" と同じ並び）
struct HaloVertex { float x, y, z, u, v, r, g, b, a; };

/// 光る線を、目の方を向く板 1 枚にする（6 頂点を足す）。u : 線に沿った位置、v : 線からの離れ（どちらも、にじむ幅を 1 とする）、a : 線の長さ
void add_halo_vertices( std::vector< HaloVertex >& vertices, const core::math::Vector& from, const core::math::Vector& to, float radius, const core::math::Vector& eye, const core::math::Vector& eye_right, const core::Color& color );

/// 光る面を、上を向いた板 1 枚にする（6 頂点を足す）。u・v は面の真ん中の線からの位置で、線のときと同じ（v は、面の縁を越えた所からが、にじみ）
void add_halo_face_vertices( std::vector< HaloVertex >& vertices, const core::math::Vector& from, const core::math::Vector& to, const core::math::Vector& up, float half_width, float radius, const core::Color& color );

/**
 * 光っている物のにじみ（HaloComponent）を描く
 *
 * 物の後ろに隠れるかを決めるために画面の深度を読むので、ふつうの物をすべて描いた後に動かす
 */
class HaloRenderSystem : public core::ecs::System< core::ecs::TransformComponent, HaloComponent >
{
public:
	HaloRenderSystem( graphics::GraphicsManager* graphics_manager, const core::TimeManager* time_manager ) : graphics_manager_( graphics_manager ), time_manager_( time_manager ) { }

	bool is_render_system() const override { return true; }
	void update() override;

private:
	graphics::GraphicsManager* graphics_manager_;
	const core::TimeManager* time_manager_;

	std::unique_ptr< core::graphics::VertexBuffer > vertex_buffer_;
	std::size_t vertex_capacity_ = 0;
	std::vector< HaloVertex > vertices_;    ///< 作業用（毎フレーム作り直す。中身は使い回す）

}; // class HaloRenderSystem

} // namespace blue_sky::ecs
