#pragma once

#include <blue_sky/type.h>

#include <array>

namespace blue_sky::graphics::stroke
{

/**
 * 手の遅れ : 視点をばねで追いかける「手」を数本持つ
 *
 * 2012 年の blue-sky-canvas-3d では、頂点ごとに「目標まで半分進む＋乱れ」で追いかけていた（Canvas::Vertex::update）。
 * ここでは視点の方を遅らせる。筆ごとにどの手で描くかを分けると、視点が動いたときに筆がばらばらに遅れ、行き過ぎて戻る。
 * 頂点ごとの状態を持たないので、筆が何本あっても手間は同じ
 */
class HandCamera
{
public:
	static constexpr int HAND_COUNT = 4;

private:
	struct Hand
	{
		float_t frequency;		///< 追いかける速さ（大きいほど速い）
		float_t damping;		///< 揺れの収まりやすさ（1 で行き過ぎない）

		std::array< Vector, 3 > value;		///< 位置・前・上
		std::array< Vector, 3 > velocity;
	};

	std::array< Hand, HAND_COUNT > hands_;
	bool is_initialized_ = false;

public:
	HandCamera();

	/// 視点を動かす（1 フレームに 1 回）。遠くへ飛んだとき（やり直しなど）は、追いかけずにその場へ移る
	void update( const Vector& eye, const Vector& front, const Vector& up, float_t elapsed_time );

	/// n 本目の手から見たビュー行列
	Matrix get_view( int n ) const;

	const Vector& get_eye( int n ) const { return hands_[ n ].value[ 0 ]; }
};

} // namespace blue_sky::graphics::stroke