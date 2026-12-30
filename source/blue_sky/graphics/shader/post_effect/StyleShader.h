#pragma once

#include "../Shader.h"

namespace blue_sky::graphics::shader::post_effect
{

/**
 * 手描き風の表現の実験（鉛筆・インク・水彩）のポストエフェクト用シェーダー（post_effect/style.hlsl）
 *
 * t0 に色、t1 に法線と深度（set_texture_at( 1, … )）を入れて使う。
 * 並びは style.hlsl の StyleConstantBuffer と同じにする（float 22 個）。
 * 既定の値は鉛筆のもの。表現ごとの値は StyleLab::set_mode が入れる
 */
class StyleShader : public Shader< StyleShader, core::graphics::shader_slot::constant_buffer::POST_EFFECT >
{
public:
	static inline const ParameterInfoList parameter_info_list = {
		{ ParameterType::FLOAT, "mode",             0.f,   0.f,   4.f  },	// 0 : 鉛筆、1 : インク、2 : 水彩、3 : 筆で塗る、4 : 描き込みの濃淡
		{ ParameterType::FLOAT, "boil_fps",         8.f,   0.f,   30.f },	// 1 秒に描き直す回数
		{ ParameterType::FLOAT, "boil_amount",      1.f,   0.f,   4.f  },	// 揺れの大きさ
		{ ParameterType::FLOAT, "line_width",       1.5f,  0.5f,  6.f  },	// 線の太さ（画素）
		{ ParameterType::FLOAT, "line_strength",    0.85f, 0.f,   1.f  },	// 線の濃さ
		{ ParameterType::FLOAT, "depth_threshold",  0.04f, 0.001f, 0.5f },	// 輪郭とみなす深度の差（割合）
		{ ParameterType::FLOAT, "normal_threshold", 0.3f,  0.01f, 1.f  },	// 折れ目とみなす法線の差
		{ ParameterType::FLOAT, "color_edge",       0.2f,  0.f,   1.f  },	// 元の模様の明るさの差から拾う線の濃さ
		{ ParameterType::FLOAT, "fill_strength",    0.5f,  0.f,   1.f  },	// 塗りの濃さ
		{ ParameterType::FLOAT, "hatch_spacing",    7.f,   2.f,   30.f },	// 斜線の間隔（画素）
		{ ParameterType::FLOAT, "hatch_strength",   0.8f,  0.f,   1.f  },	// 斜線の濃さ
		{ ParameterType::FLOAT, "region_radius",    20.f,  2.f,   60.f },	// 面の色を作るためにぼかす範囲（画素）
		{ ParameterType::FLOAT, "levels",           3.f,   2.f,   8.f  },	// 陰の段の数（インク）
		{ ParameterType::FLOAT, "bleed",            6.f,   0.f,   20.f },	// にじみのずれ（画素。水彩）
		{ ParameterType::FLOAT, "edge_darken",      0.7f,  0.f,   1.f  },	// 輪郭に絵の具がたまる濃さ（水彩）
		{ ParameterType::FLOAT, "granulation",      0.4f,  0.f,   1.f  },	// 紙の目に絵の具が沈む粒の濃さ（水彩）
		{ ParameterType::FLOAT, "detail",           0.15f, 0.f,   1.f  },	// 元の細かい模様をどれだけ残すか
		{ ParameterType::FLOAT, "saturation",       0.8f,  0.f,   2.f  },	// 彩度
		{ ParameterType::FLOAT, "tone_bias",        0.f,   -0.5f, 0.5f },	// 陰の寄せ方（+ で暗く、- で明るく）
		{ ParameterType::FLOAT, "paper_grain",      1.f,   0.f,   3.f  },	// 紙の目の濃さ
		{ ParameterType::FLOAT, "paper_white",      0.f,   0.f,   1.f  },	// 塗りの隙間に紙の白をどれだけ見せるか（鉛筆）
		{ ParameterType::FLOAT, "stroke_size",      10.f,  3.f,   40.f },	// 筆の幅（画素。筆で塗る・描き込みの濃淡）
	};

public:
	StyleShader( GraphicsManager* graphics_manager, const char_t* input_layout_name = "2d", const char_t* effect_technique_name = "post_effect_style" )
		: Shader( graphics_manager, input_layout_name, effect_technique_name, { ShaderStage::PS } )
	{

	}

	StyleShader* clone() const override { return new StyleShader( *this ); }

	void bind() const override
	{
		Shader::bind();

		// 揺れに経過時間（Time）、陰に光の向きとビュー行列（Light・View）を使う
		get_frame_constant_buffer()->bind_to_ps();
	}
};

} // namespace blue_sky::graphics::shader::post_effect
