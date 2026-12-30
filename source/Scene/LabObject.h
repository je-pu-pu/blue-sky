#pragma once

#include <blue_sky/type.h>

#include <core/ecs/type.h>

#include <sol/sol.hpp>

#include <functional>
#include <vector>

namespace core::ecs { class EntityManager; }
namespace core::graphics { class Shader; }

namespace blue_sky
{

class ClonedResources;

namespace graphics { class GraphicsManager; }
namespace ecs { struct VertexListComponent; }

/**
 * 表現の実験室の main.lua に渡す、物 1 つ
 *
 * 形は、モデルか、頂点の一覧（線・点・粒）のどちらか。
 * 物は番号（EntityId）で指すので、片付けた後に触っても壊れず、理由の付いた誤りになる（誤りは例外で伝える）
 */
class LabObject
{
public:
	using SetLabel = std::function< void( core::ecs::EntityId, const string_t& ) >;

private:
	graphics::GraphicsManager* graphics_manager_;
	core::ecs::EntityManager* entity_manager_;
	ClonedResources* resources_;
	core::ecs::EntityId id_;
	SetLabel set_label_;

	template< typename Component > Component* find() const;
	Transform& transform() const;
	ecs::VertexListComponent& vertex_list( const char_t* function_name ) const;

	std::vector< core::graphics::Shader* > get_shaders() const;
	core::graphics::Shader* clone_shader( const string_t& name ) const;

public:
	LabObject( graphics::GraphicsManager*, core::ecs::EntityManager*, ClonedResources*, core::ecs::EntityId, SetLabel );

	/// main.lua で使えるようにする
	static void bind( sol::state& );

	void set_position( float_t x, float_t y, float_t z );
	void move( float_t x, float_t y, float_t z );
	void set_rotation( float_t x, float_t y, float_t z );		///< 度
	void rotate( float_t x, float_t y, float_t z );				///< 度
	void set_transform( const Vector& position, const Quaternion& rotation );
	void set_visible( bool );
	void set_label( const string_t& );

	/// 見た目を替える。物の色の画像は引き継ぐ。骨のあるモデルなら、骨で動く版を選ぶ。group を渡すと、その番号（1 から）の面のまとまりだけを替える
	void set_shader( const string_t& look, sol::optional< int > group );

	/// シェーダーの cbuffer Material の値を変える
	void set( const string_t& name, float_t x, sol::optional< float_t > y, sol::optional< float_t > z, sol::optional< float_t > w );

	/// シェーダーの画像を替える。name はシェーダーの Texture2D の名前
	void set_texture( const string_t& name, const string_t& path );

	/// 骨のあるモデルの動きを、繰り返し再生する
	void play_animation( const string_t& name, sol::optional< float_t > speed );

	/// 線を入れ替える。{ x, y, z, r, g, b } を 2 つずつ結ぶ
	void set_lines( const sol::table& );

	void add_point( float_t x, float_t y, float_t z, float_t size, float_t r, float_t g, float_t b );
	void add_point_cube( int side_count, float_t size );		///< 1 辺が 2 の立方体に、場所ごとに違う色の点を詰める（端は暗くする）
	void erase_points( float_t x, float_t y, float_t z, float_t radius );
	void clear_points();
	size_t point_count() const;
};

} // namespace blue_sky
