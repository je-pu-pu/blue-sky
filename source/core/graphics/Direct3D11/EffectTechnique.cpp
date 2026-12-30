#include "EffectTechnique.h"
#include "EffectPass.h"
#include "Direct3D11.h"

#include <algorithm>

namespace core::graphics::direct_3d_11
{

namespace
{

/// 1 つの段階が読むものを、technique 全体の一覧に足す（同じものは、読む段階だけを足す）
void merge( TechniqueInterface& to, const TechniqueInterface& from )
{
	for ( const auto& b : from.constant_buffers )
	{
		const auto i = std::ranges::find( to.constant_buffers, b.name, & ShaderConstantBuffer::name );
		if ( i != to.constant_buffers.end() ) { i->stages |= b.stages; } else { to.constant_buffers.push_back( b ); }
	}

	for ( const auto& t : from.textures )
	{
		const auto i = std::ranges::find( to.textures, t.name, & ShaderTexture::name );
		if ( i != to.textures.end() ) { i->stages |= t.stages; } else { to.textures.push_back( t ); }
	}

	if ( ! from.vertex_elements.empty() ) { to.vertex_elements = from.vertex_elements; }
	if ( from.topology != PrimitiveTopology::TRIANGLE_LIST ) { to.topology = from.topology; }
}

} // namespace

EffectTechnique::EffectTechnique( Direct3D* direct_3d, const PassSetupList* setup_list )
{
	rebind( direct_3d, setup_list );
}

void EffectTechnique::rebind( Direct3D* direct_3d, const PassSetupList* setup_list )
{
	pass_list_.clear();
	interface_ = { };

	if ( ! setup_list )
	{
		return;
	}

	for ( const auto& setup : *setup_list )
	{
		for ( const auto& shader : setup.shader_list )
		{
			if ( shader && * shader ) { merge( interface_, ( * shader )->interface_of_stage ); }
		}

		pass_list_.push_back( std::make_unique< EffectPass >( direct_3d, setup ) );
	}
}

EffectTechnique::~EffectTechnique() = default;

} // namespace core::graphics::direct_3d_11
