#pragma once

#include <blue_sky/ecs/component/VertexListComponent.h>
#include <core/ecs/component/ParticleSystemComponent.h>
#include <core/ecs/System.h>

namespace blue_sky::ecs
{

/**
 * 粒（core::ecs::ParticleSystemComponent）の今の位置と速さを、描く頂点の一覧へ写す System
 *
 * 粒を動かす core::ecs::ParticleSystem の後に動かす
 */
class ParticleVertexSystem : public core::ecs::System< core::ecs::ParticleSystemComponent, VertexListComponent >
{
public:
	void update() override
	{
		using Vertex = core::ecs::ParticleSystemComponent::Vertex;
		static_assert( sizeof( Vertex ) == sizeof( float_t ) * VertexListComponent::PARTICLE.float_count );

		for ( auto& i : get_component_list() )
		{
			const auto& particles = std::get< core::ecs::ParticleSystemComponent* >( i.second )->particle_list;
			auto& list = * std::get< VertexListComponent* >( i.second );

			const auto* begin = reinterpret_cast< const float_t* >( particles.data() );
			list.vertices.assign( begin, begin + particles.size() * list.layout.float_count );
			list.is_changed = true;
		}
	}
};

} // namespace blue_sky::ecs
