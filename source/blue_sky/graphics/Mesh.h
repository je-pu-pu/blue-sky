#pragma once

#include <blue_sky/type.h>
#include <blue_sky/graphics/LocalBounds.h>
#include <blue_sky/graphics/stroke/StrokeBuilder.h>

#include <core/graphics/Mesh.h>
#include <core/graphics/VertexGroup.h>
#include <core/graphics/Texture.h>

#include <common/math.h>

#include <memory>
#include <vector>
#include <cassert>

namespace blue_sky::graphics
{

/**
 * blue-sky 頂点情報
 * 
 * 頂点の形は位置・法線・UV に固定（スキニングの重みは別のバッファ）。ほかの形が要るときは、頂点の型ごとに Mesh を分ける
 */
struct Vertex : public core::graphics::Vertex
{
	Vector3 Position;
	Vector3 Normal;
	Vector2 TexCoord;

	Vertex( const Vector3& pos = Vector3( 0.f, 0.f, 0.f ), const Vector3& norm = Vector3( 0.f, 0.f, 0.f ), const Vector2& uv = Vector2( 0.f, 0.f ) )
		: Position( pos )
		, Normal( norm )
		, TexCoord( uv )
	{

	}

	bool operator < ( const Vertex& v ) const
	{
		return
			( Position <  v.Position ) ||
			( Position == v.Position && Normal <  v.Normal ) ||
			( Position == v.Position && Normal == v.Normal && TexCoord < v.TexCoord );
	}
};

/**
 * blue-sky メッシュ
 *
 */
class Mesh : public core::graphics::Mesh
{
public:
	using Vertex			= blue_sky::graphics::Vertex;
	using VertexGroup		= core::graphics::VertexGroup;
	using Texture			= core::graphics::Texture;
	
	using Position			= Vector3;
	using Normal			= Vector3;
	using TexCoord			= Vector2;

	using PositionList		= std::vector< Position >;
	using NormalList		= std::vector< Normal >;
	using TexCoordList		= std::vector< TexCoord >;

	using VertexList		= std::vector< Vertex >;
	using VertexGroupList	= std::vector< std::unique_ptr< VertexGroup > >;

	using Index				= VertexGroup::Index;
	using IndexCountList	= std::vector< VertexGroup::IndexList::size_type >;

	class Buffer
	{
	public:
		enum class Type
		{
			DEFAULT,
			UPDATABLE,
		};

	private:
		Type type_;
		Mesh* mesh_;

	protected:
		VertexList& get_vertex_list() { return mesh_->vertex_list_; }
		const VertexList& get_vertex_list() const { return mesh_->vertex_list_; }
		
		VertexWeightList& get_vertex_weight_list() { return mesh_->vertex_weight_list_; }
		const VertexWeightList& get_vertex_weight_list() const { return mesh_->vertex_weight_list_; }
		
		VertexGroupList& get_vertex_group_list() { return mesh_->vertex_group_list_; }
		const VertexGroupList& get_vertex_group_list() const { return mesh_->vertex_group_list_; }

		IndexCountList& get_index_count_list() { return mesh_->index_count_list_; }
		const IndexCountList& get_index_count_list() const { return mesh_->index_count_list_; }

	public:
		Buffer( Type type )
			: type_( type )
			, mesh_( nullptr )
		{ }

		virtual ~Buffer()
		{ }

		void set_mesh( Mesh* m ) { mesh_ = m; }
		Type get_type() const { return type_; }

		// 形が変わったときは create_vertex_buffer() / create_index_buffer() で作り直す（CityGenerator）。
		// 以前は中身が空の update_vertex_buffer() / update_index_buffer() があり、呼んでも何も起きなかった
		virtual void create_vertex_buffer() = 0;
		virtual void create_index_buffer() = 0;

		virtual void bind() const = 0;
		virtual void render( uint_t ) const = 0;
		virtual void render_instanced( uint_t n, uint_t instance_count ) const = 0;

	};

protected:
	VertexList			vertex_list_;
	VertexWeightList	vertex_weight_list_;
	VertexGroupList		vertex_group_list_;
	IndexCountList		index_count_list_;

	std::unique_ptr< Buffer > buffer_;

	LocalBounds			bounds_;		///< 頂点を囲む箱（calculate_bounds で求める。求めていなければ空）

	using SurfaceTriangleList = std::vector< stroke::SurfaceTriangle >;
	std::shared_ptr< const SurfaceTriangleList > surface_;	///< 面の三角形（筆のデータの元。keep_surface で残す）

public:
	explicit Mesh( Buffer* b )
		: buffer_( b )
	{
		buffer_->set_mesh( this );
	}

	virtual ~Mesh()	override { }

	void add_vertex( const core::graphics::Vertex& v ) override { vertex_list_.push_back( static_cast< const Vertex& >( v ) ); }
	size_t get_vertex_count() const override { return vertex_list_.size(); }

	void add_vertex_weight( const VertexWeight& w ) override { vertex_weight_list_.push_back( w ); }

	VertexGroup* create_vertex_group() override;
	VertexGroup* get_vertex_group_at( size_t ) override;

	size_t get_rendering_vertex_group_count() const override { return index_count_list_.size(); }

	void invert_vertex_z() override;
	void flip_polygon() override;

	inline VertexList& get_vertex_list() { return vertex_list_; }
	inline const VertexList& get_vertex_list() const { return vertex_list_; }

	inline VertexGroupList& get_vertex_group_list() { return vertex_group_list_; }
	inline const VertexGroupList& get_vertex_group_list() const { return vertex_group_list_; }

	void optimize();

	void create_vertex_buffer() { buffer_->create_vertex_buffer(); }
	void create_index_buffer() { buffer_->create_index_buffer(); }

	/// 頂点を囲む箱を、今の頂点の一覧から求めて覚える（頂点の一覧を消す前に呼ぶ。GraphicsManager::load_mesh）
	void calculate_bounds()
	{
		bounds_ = LocalBounds();

		for ( const auto& v : vertex_list_ )
		{
			bounds_.add( v.Position );
		}
	}

	/// 頂点を囲む箱（求めていなければ空。見えない物を描かないために使う）
	const LocalBounds& get_bounds() const { return bounds_; }

	/// 面の三角形を、筆のデータを作るために残す（頂点の一覧を消す前に呼ぶ。手描き風の表現の実験）
	void keep_surface();

	/// 残した面の三角形（残していなければ nullptr。読み直すと別のものになる）
	const std::shared_ptr< const SurfaceTriangleList >& get_surface() const { return surface_; }

	void clear_vertex_list();
	void clear_vertex_weight_list();
	void clear_vertex_group_list();

	void bind() const override { buffer_->bind(); }
	void render( uint_t n ) const override { buffer_->render( n ); }
	void render_instanced( uint_t n, uint_t instance_count ) const override { buffer_->render_instanced( n, instance_count ); }

}; // class Mesh

} // namespace blue_sky::graphics
