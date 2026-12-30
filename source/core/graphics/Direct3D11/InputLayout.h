#pragma once

#include <core/graphics/InputLayout.h>
#include <core/DirectX.h>
#include <d3d11.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace core::graphics::direct_3d_11
{

/**
 * ID3D11InputLayout のラッパークラス
 *
 */
class InputLayout : public core::graphics::InputLayout
{
private:
	com_ptr< ID3D11InputLayout > input_layout_;
	std::vector< std::string > element_names_;

public:
	InputLayout( ID3D11InputLayout* input_layout, const D3D11_INPUT_ELEMENT_DESC layout[], UINT size )
		: input_layout_( input_layout )
	{
		for ( UINT n = 0; n < size; n++ )
		{
			element_names_.push_back( make_element_name( layout[ n ].SemanticName, layout[ n ].SemanticIndex ) );
		}

		std::ranges::sort( element_names_ );
	}

	/// 頂点が持つものの名前（並びは名前の順。TechniqueInterface::vertex_elements と比べる）
	const std::vector< std::string >& get_element_names() const { return element_names_; }

	/// 意味の名前と番号をつなぐ（HLSL は大文字と小文字を区別しないので、大文字にそろえる）
	static std::string make_element_name( const char* semantic_name, UINT semantic_index )
	{
		std::string name = semantic_name;
		std::ranges::transform( name, name.begin(), [] ( unsigned char c ) { return static_cast< char >( std::toupper( c ) ); } );
		return name + std::to_string( semantic_index );
	}

	ID3D11InputLayout* get_input_layout() const
	{
		return input_layout_.get();
	}

}; // class InputLayout

} // namespace namespace core::graphics::direct_3d_11
