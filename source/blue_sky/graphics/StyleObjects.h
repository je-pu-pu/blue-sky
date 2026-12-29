#pragma once

#include <blue_sky/type.h>
#include <blue_sky/graphics/ObjectLayer.h>

#include <functional>

namespace core::graphics
{
	class ConstantBuffer;
}

namespace blue_sky::graphics
{

class Mesh;

/// 筆を 1 本ずつ描く物体
struct StrokeObject
{
	const Mesh* mesh;
	Vector size;			///< 筆を作るときの、面の大きさ（倍率）。引き伸ばした箱では、伸ばした後の大きさで筆を作る（筆は伸びない）
	Matrix world;			///< size を掛けた後の面を、世界に置く行列
	const core::graphics::ConstantBuffer* constant_buffer;	///< world を書いてある物体の定数
};

/**
 * 手描き風の表現を掛ける、見えている物体の一覧（StyleLab に渡す。物体の持ち方はシーンごとに違う）
 */
class StyleObjects
{
public:
	virtual ~StyleObjects() = default;

	/// 見えている面の、向きと距離を描く
	virtual void render_normal_depth( ObjectLayer layer ) = 0;

	/// 筆を 1 本ずつ描く物体を渡す（骨で動く物は渡さない）
	virtual void for_each_stroke_object( const std::function< void( const StrokeObject& ) >& function, ObjectLayer layer ) = 0;

	/// 筆を描くと深度が筆のものに替わる。後で深度を使う物（煙など）を描くシーンは、ここで物体の深度を書き戻す
	virtual void restore_depth() { }
};

} // namespace blue_sky::graphics
