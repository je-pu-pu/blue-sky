#pragma once

#include <core/math/Vector.h>

#include <vector>

namespace blue_sky
{

/// 地面と箱の集まりを、NavMesh::build() に渡す三角形にする
class NavMeshBoxes
{
public:
	/// 地面（-half..half の正方形, y = 0）
	void add_ground( float half )
	{
		const int v0 = add_vertex( -half, 0.f, -half );
		const int v1 = add_vertex(  half, 0.f, -half );
		const int v2 = add_vertex(  half, 0.f,  half );
		const int v3 = add_vertex( -half, 0.f,  half );

		// 上向きの面になる巻き順
		add_triangle( v0, v2, v1 );
		add_triangle( v0, v3, v2 );
	}

	/// bottom から top までの箱（底の面は張らない）
	void add_box( const core::math::Vector& center, const core::math::Vector& half, float bottom, float top )
	{
		const float x0 = center.x() - half.x(), x1 = center.x() + half.x(), z0 = center.z() - half.z(), z1 = center.z() + half.z();
		const int b0 = add_vertex( x0, bottom, z0 ), b1 = add_vertex( x1, bottom, z0 ), b2 = add_vertex( x1, bottom, z1 ), b3 = add_vertex( x0, bottom, z1 );
		const int t0 = add_vertex( x0, top, z0 ), t1 = add_vertex( x1, top, z0 ), t2 = add_vertex( x1, top, z1 ), t3 = add_vertex( x0, top, z1 );
		add_triangle( b0, t0, t1 ); add_triangle( b0, t1, b1 );  // 側面 -Z
		add_triangle( b1, t1, t2 ); add_triangle( b1, t2, b2 );  // 側面 +X
		add_triangle( b2, t2, t3 ); add_triangle( b2, t3, b3 );  // 側面 +Z
		add_triangle( b3, t3, t0 ); add_triangle( b3, t0, b0 );  // 側面 -X
		add_triangle( t0, t2, t1 ); add_triangle( t0, t3, t2 );  // 上面 +Y
	}

	const std::vector< float >& get_vertices() const { return vertices_; }
	const std::vector< int >& get_triangles() const { return triangles_; }
	int get_vertex_count() const { return static_cast< int >( vertices_.size() / 3 ); }
	int get_triangle_count() const { return static_cast< int >( triangles_.size() / 3 ); }

private:
	int add_vertex( float x, float y, float z )
	{
		vertices_.insert( vertices_.end(), { x, y, z } );
		return get_vertex_count() - 1;
	}

	void add_triangle( int a, int b, int c ) { triangles_.insert( triangles_.end(), { a, b, c } ); }

	std::vector< float > vertices_;
	std::vector< int > triangles_;
};

} // namespace blue_sky
