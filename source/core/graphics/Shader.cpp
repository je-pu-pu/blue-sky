#include "Shader.h"
#include <common/exception.h>
#include <common/serialize.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <string>

#include <core/graphics/Mesh.h>
#include <core/graphics/Model.h>
#include <core/graphics/Texture.h>
#include <portable-file-dialogs.h>

namespace core::graphics
{

void Shader::render_model( const Model* model ) const
{
	const auto* mesh = model->get_mesh();

	mesh->bind();

	for ( uint_t n = 0; n < mesh->get_rendering_vertex_group_count(); n++ )
	{
		render( mesh, n );
	}
}

/**
 * シェーダーのパラメーターを操作するための GUI を描画する
 */
void Shader::render_parameter_gui()
{
	ImGui::Begin( get_name() );

	for ( const auto& p : get_parameter_list() )
	{
		const char* name = p.name.c_str();

		// 値の大きさに合わせて動く幅を決める（0.001 くらいの値も、100 くらいの値も合わせられるように）
		const auto get_speed = [] ( float_t value ) { return std::max( std::abs( value ), 0.01f ) * 0.01f; };

		if ( p.is_int )
		{
			auto n = get_int( name );
			if ( ImGui::DragInt( name, & n ) ) { set_int( name, n ); }
		}
		else if ( p.component_count == 1 )
		{
			auto f = get_float( name );
			if ( ImGui::DragFloat( name, & f, get_speed( f ), 0.f, 0.f, "%.5f" ) ) { set_float( name, f ); }
		}
		else if ( p.component_count == 4 )
		{
			auto c = get_color( name );
			if ( ImGui::ColorEdit4( name, & c.r() ) ) { set_color( name, c ); }
		}
		else
		{
			const auto v = get_vector( name );
			float_t values[] = { v.x(), v.y(), v.z() };
			if ( ImGui::DragScalarN( name, ImGuiDataType_Float, values, p.component_count, 0.01f ) ) { set_vector( name, Vector( values[ 0 ], values[ 1 ], values[ 2 ] ) ); }
		}
	}

	// 上限を付ける（テクスチャのスロットの数まで。以前は nullptr まで回していて、どの番号でも同じテクスチャを返すシェーダーで終わらなかった）
	constexpr int MAX_TEXTURE_SLOTS = 16;

	for ( int n = 0; n < MAX_TEXTURE_SLOTS; n++ )
	{
		const auto* t = get_texture_at( n );

		if ( ! t )
		{
			break;
		}

		// imgui で描けないテクスチャ（描画先など）で終える（以前は Direct3D 11 のテクスチャへ dynamic_cast して確かめていた）
		void* const texture_id = t->get_imgui_texture_id();

		if ( ! texture_id )
		{
			break;
		}

		if ( ImGui::ImageButton( texture_id, ImVec2( 64, 64 ) ) )
		{
			 auto file = pfd::open_file( "image file", "./", { "Image files (.png)", "*.png" } );

			 for ( auto const &name : file.result() )
			 {
				 auto* new_texture = load_texture_from_file( name.c_str() );

				 if ( ! new_texture )
				 {
					 continue;
				 }

				 set_texture_at( n, new_texture );
			 }
		}
	}

	ImGui::End();
}

} // namespace core::graphics
