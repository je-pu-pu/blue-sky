#pragma once

#include <core/ecs/Component.h>
#include <core/ecs/type.h>
#include <core/graphics/Shader.h>
#include <core/math/Vector.h>

#include <vector>

namespace blue_sky::ecs
{

/// 敵の体の動き。胴は敵の Entity 自身、ほかの部分は飾りの Entity（当たりは無い）
struct RobotBodyComponent : public core::ecs::Component
{
	struct Part
	{
		core::ecs::EntityId entity_id;
		core::math::Vector size;
		core::graphics::ShaderHandle shader;
	};
	std::vector< Part > parts;					///< 頭・目・左腕・右腕・銃・頭の灯・胸の灯・背中のスイッチの台・押しボタン の順。銃を持たないロボットは、銃の代わりに右手、最後に左手
	core::math::Vector size{ 0.62f, 1.30f, 0.40f };	///< 立っているときの胴の大きさ (m)
	core::graphics::ShaderHandle shader;		///< 胴

	float clock = 0.f;
	float arm = 0.f;							///< 銃を持つ腕の上がり具合 (0 : 下げている / 1 : こちらを向ききった)
	float ready = 0.f;							///< 警戒して、銃を少し持ち上げている具合
	float lean = 0.f;							///< 前のめりの具合 (m)
	float button = 0.f;							///< 背中のボタンの押され具合 (0 : 出ている / 1 : 引っ込んでいる)
	float head_yaw = 0.f;						///< 首の向き（体に対して）
	float lamp_power[ 3 ] = {};					///< 灯の明るさ（目・頭・胸）
	core::math::Vector lamp_position[ 3 ];
};

} // namespace blue_sky::ecs
