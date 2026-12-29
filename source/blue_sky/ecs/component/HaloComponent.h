#pragma once

#include <core/ecs/Component.h>
#include <core/type.h>
#include <core/math/Vector.h>

namespace blue_sky::ecs
{

/**
 * 光っている物の、まわりへにじむ光
 *
 * TransformComponent のある Entity に付けると、HaloRenderSystem が描く。物そのものは別に描いておく。
 * from と to を離すと棒の形（センサー・蛍光灯）、同じにすると点（電球・ランプ）になる。
 * half_width を入れると、from から to までの、上を向いた四角い面の全体が光る（床の板）。物の後ろでは隠れる
 */
struct HaloComponent : public core::ecs::Component
{
	core::math::Vector from, to;							///< 光る線の両端 (m)。Transform の位置からのずれ（向きは Transform に合わせて回る）
	core::Color color = core::Color( 1.f, 0.9f, 0.7f, 1.f );
	float half_width = 0.f;									///< 面の、線に直角な幅の半分 (m)。0 なら線か点
	float radius = 0.4f;									///< にじむ幅 (m)
	float power = 1.f;										///< 明るさ。0 なら消えている
	float core = 0.04f;										///< 芯の太さ (m)。ここは、白く飛ぶほど明るい
	float front = 0.f;										///< 目の方へ、この分だけ出して描く (m)。床の板や鐘のように厚みのある物で、にじみが物に埋もれないように
	float pulse = 0.f, pulse_speed = 0.f;					///< ゆらぎの深さ (0..1) と速さ (rad/s)
};

} // namespace blue_sky::ecs
