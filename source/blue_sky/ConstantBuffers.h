#pragma once

#include <blue_sky/type.h>
#include <core/graphics/ShaderSlots.h>
#include <core/ConstantBuffers.h>

namespace blue_sky
{

struct GameConstantBufferData
{
	float_t screen_width;
	float_t screen_height;
	float_t dummy[ 2 ];
};

struct FrameConstantBufferData
{
	Matrix view;
	Matrix projection;
	Vector light;

	float_t time = 0.f;
	u32_t time_beat = 0;
	float_t tess_factor = 1.f;
	float_t beat_progress = 0.f; // ビート進行度 (1.0 → 0.0)

	// モーションベクトル算出用の前フレーム行列 ( 末尾追記で既存オフセット不変 )
	Matrix prev_view;
	Matrix prev_projection;
};

struct FrameDrawingConstantBufferData
{
	Color shadow_color;
	Color shadow_paper_color;

	float_t accent;
	u32_t line_type;
	float_t dummy[ 2 ] = { 0, 0 };

	FrameDrawingConstantBufferData()
		: shadow_color( 0.f, 0.f, 0.f, 0.f )
		, shadow_paper_color( 0.f, 0.f, 0.f, 0.f )
		, accent( 0.f )
		, line_type( 0 )
	{ }
};

using ObjectConstantBufferData		= core::ObjectConstantBufferData;
using BoneConstantBufferData		= core::BoneConstantBufferData;

using GameConstantBuffer			= core::graphics::ConstantBufferTyped< GameConstantBufferData, core::graphics::shader_slot::constant_buffer::GAME >;
using FrameConstantBuffer			= core::graphics::ConstantBufferWithData< FrameConstantBufferData, core::graphics::shader_slot::constant_buffer::FRAME >;
using FrameDrawingConstantBuffer	= core::graphics::ConstantBufferWithData< FrameDrawingConstantBufferData, core::graphics::shader_slot::constant_buffer::FRAME_DRAWING >;
using ObjectConstantBuffer			= core::ObjectConstantBuffer;
using ObjectConstantBufferWithData	= core::ObjectConstantBufferWithData;
using BoneConstantBuffer			= core::BoneConstantBuffer;

} // namespace blue_sky
