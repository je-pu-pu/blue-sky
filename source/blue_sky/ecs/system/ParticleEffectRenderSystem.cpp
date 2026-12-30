#include "ParticleEffectRenderSystem.h"

#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

namespace
{

float dot( const Vector& a, const Vector& b ) { return a.x() * b.x() + a.y() * b.y() + a.z() * b.z(); }

} // namespace

void ParticleEffectRenderSystem::update()
{
	if ( get_component_list().empty() ) { return; }

	auto* shader = graphics_manager_->get_shader( "particle_effect" );
	auto* depth  = graphics_manager_->get_depth_texture();
	if ( ! shader || ! depth ) { return; }

	// 目の右・上・前
	const auto eye_to_world = graphics_manager_->get_frame_render_data()->data().view.inverse();
	const Vector right   = Vector( 1.f, 0.f, 0.f, 0.f ) * eye_to_world;
	const Vector up      = Vector( 0.f, 1.f, 0.f, 0.f ) * eye_to_world;
	const Vector forward = Vector( 0.f, 0.f, 1.f, 0.f ) * eye_to_world;

	const Vector to_sun = graphics_manager_->get_direction_to_sun();
	const float sun_x = dot( to_sun, right ), sun_y = dot( to_sun, up ), sun_z = dot( to_sun, forward );

	// 効果が重なっても正しく見えるよう、全部の効果の粒をまとめて、奥から順に並べる
	items_.clear();
	for ( auto& i : get_component_list() )
	{
		const auto* e = std::get< ParticleEffectComponent* >( i.second );
		const Vector center = std::get< core::ecs::TransformComponent* >( i.second )->transform.get_position();
		for ( const auto& p : e->particles )
		{
			auto state = effect::get_state( *e->setting, p, e->age );
			state.alpha *= e->fade;
			if ( state.alpha > 0.004f ) { items_.push_back( { dot( center + state.offset, forward ), center, state, & p, e } ); }
		}
	}
	if ( items_.empty() ) { return; }
	std::sort( items_.begin(), items_.end(), [] ( const Item& a, const Item& b ) { return a.depth > b.depth; } );

	if ( vertex_capacity_ < items_.size() * 6 )
	{
		vertex_capacity_ = ( std::max )( items_.size() * 6, vertex_capacity_ * 2 );
		vertex_buffer_ = graphics_manager_->create_dynamic_vertex_buffer( sizeof( Vertex ), vertex_capacity_ );
	}

	const auto sample_count = depth->get_multi_sample_count();
	shader->set_texture_at( sample_count > 1 ? 6 : 1, depth );
	shader->set_float( "depth_sample_count", static_cast< float >( sample_count ) );

	// 深度を読むので、描いている間だけ描画先から深度を外す
	const auto screen = graphics_manager_->keep_render_target();
	graphics_manager_->set_default_render_target( false );
	graphics_manager_->set_input_layout( "sprite" );
	graphics_manager_->set_primitive_topology( core::graphics::PrimitiveTopology::TRIANGLE_LIST );

	// 同じ種類の効果が続く間を、1 回で描く
	for ( std::size_t begin = 0; begin < items_.size(); )
	{
		const auto& setting = *items_[ begin ].effect->setting;
		std::size_t end = begin;
		vertices_.clear();
		for ( ; end < items_.size() && items_[ end ].effect->setting == & setting; ++end )
		{
			const auto& p = *items_[ end ].particle;
			const auto& s = items_[ end ].state;
			const auto& e = *items_[ end ].effect;
			const Vector center = items_[ end ].center + s.offset;
			const float c = std::cos( s.angle ), n = std::sin( s.angle );
			const Vector axis_x = ( right * c + up * n ) * s.size;
			const Vector axis_y = ( up * c - right * n ) * s.size;

			float r = 0.6f, g = 0.6f, b = 0.6f;
			if ( setting.is_shaded )
			{
				// 日の向きを絵の向きに直し、右・上・左から当てた明るさを混ぜる。正面（背後）からの分は、3 つを同じだけ混ぜる
				const float x = ( sun_x * c + sun_y * n ) * ( p.is_flipped ? -1.f : 1.f );
				const float y = sun_y * c - sun_x * n;
				const float flat  = 0.45f * ( sun_z * sun_z + ( y < 0.f ? y * y : 0.f ) );
				const float power = p.sun * ( 0.60f + 0.40f * std::clamp( dot( s.offset, to_sun ) / e.radius, -1.f, 1.f ) );    // 日の来る側ほど明るい
				r = ( flat + ( x > 0.f ? x * x : 0.f ) ) * power;
				g = ( flat + ( y > 0.f ? y * y : 0.f ) ) * power;
				b = ( flat + ( x < 0.f ? x * x : 0.f ) ) * power;
			}

			auto add = [&] ( float cx, float cy )
			{
				const Vector v = center + axis_x * cx + axis_y * cy;
				const float tu = ( ( p.is_flipped ? -cx : cx ) * 0.5f + 0.5f + static_cast< float >( p.tile % setting.columns ) ) / setting.columns;
				const float tv = ( 0.5f - cy * 0.5f + static_cast< float >( p.tile / setting.columns ) ) / setting.rows;
				vertices_.push_back( { v.x(), v.y(), v.z(), tu, tv, r, g, b, s.alpha } );
			};
			add( -1.f, 1.f ); add( 1.f, 1.f ); add( -1.f, -1.f );
			add( -1.f, -1.f ); add( 1.f, 1.f ); add( 1.f, -1.f );
		}
		begin = end;

		auto* texture = graphics_manager_->load_texture( setting.texture.c_str() );
		if ( ! texture ) { continue; }    // 理由は読む側がログに残す

		vertex_buffer_->update( vertices_.data(), vertices_.size() );
		shader->set_texture_at( 0, texture );
		shader->set_color( "sun",   setting.sun_color );
		shader->set_color( "shade", setting.shade_color );
		shader->set_float( "softness", setting.softness );
		shader->set_float( "near", setting.near_fade );
		shader->update();
		graphics_manager_->render_technique( "particle_effect", [&] { shader->bind(); vertex_buffer_->draw( vertices_.size() ); } );
	}
}

} // namespace blue_sky::ecs
