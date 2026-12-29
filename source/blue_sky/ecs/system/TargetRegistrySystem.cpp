#include "TargetRegistrySystem.h"

namespace blue_sky::ecs
{

void TargetRegistrySystem::update()
{
	targets_.clear();

	for ( auto& pair : get_component_list() )
	{
		auto* transform   = std::get< TransformComponent* >( pair.second );
		auto* perceivable = std::get< PerceivableComponent* >( pair.second );

		if ( perceivable->is_hidden ) { continue; }

		PerceptibleTarget t;
		t.position       = transform->transform.get_position();
		t.emitting_noise = perceivable->emitting_noise;
		t.noise_loudness = perceivable->noise_loudness;
		t.id              = pair.first;
		t.visibility      = perceivable->visibility;
		t.is_traced_to_end = perceivable->is_traced_to_end;
		t.body_position   = t.position + perceivable->body_offset;
		targets_.push_back( t );
	}
}

} // namespace blue_sky::ecs
