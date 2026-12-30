#include "HaloRenderSystem.h"

#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/TimeManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

namespace
{

float dot( const Vector& a, const Vector& b ) { return a.x() * b.x() + a.y() * b.y() + a.z() * b.z(); }
Vector cross( const Vector& a, const Vector& b ) { return Vector( a.y() * b.z() - a.z() * b.y(), a.z() * b.x() - a.x() * b.z(), a.x() * b.y() - a.y() * b.x() ); }

} // namespace

void add_halo_vertices( std::vector< HaloVertex >& vertices, const Vector& from, const Vector& to, float radius, const Vector& eye, const Vector& eye_right, const core::Color& color )
{
	const Vector to_eye = eye - ( from + to ) * 0.5f;
	const float distance = to_eye.length();
	if ( distance < 0.05f || radius <= 0.f ) { return; }
	const Vector facing = to_eye * ( 1.f / distance );

	// 線を、目に直角な面へ写す。まっすぐ向かってくる線は、点と同じ丸になる
	const Vector line = to - from;
	const Vector flat = line - facing * dot( line, facing );
	const float length = flat.length();
	Vector along = length > 0.001f ? flat * ( 1.f / length ) : eye_right - facing * dot( eye_right, facing );
	along = along * ( 1.f / ( std::max )( 0.001f, along.length() ) );
	const Vector side = cross( facing, along );

	const float end = length / radius;
	auto add = [&] ( bool is_end, float v )
	{
		const Vector p = ( is_end ? to + along * radius : from - along * radius ) + side * ( v * radius );
		vertices.push_back( { p.x(), p.y(), p.z(), is_end ? end + 1.f : -1.f, v, color.r(), color.g(), color.b(), end } );
	};
	add( false, 1.f ); add( true, 1.f ); add( false, -1.f );
	add( false, -1.f ); add( true, 1.f ); add( true, -1.f );
}

void add_halo_face_vertices( std::vector< HaloVertex >& vertices, const Vector& from, const Vector& to, const Vector& up, float half_width, float radius, const core::Color& color )
{
	const Vector line = to - from;
	const float length = line.length();
	if ( length < 0.001f || radius <= 0.f ) { return; }
	const Vector along = line * ( 1.f / length ), side = cross( up, along );

	const float end = length / radius, edge = half_width / radius + 1.f;
	auto add = [&] ( bool is_end, float v )
	{
		const Vector p = ( is_end ? to + along * radius : from - along * radius ) + side * ( v * radius );
		vertices.push_back( { p.x(), p.y(), p.z(), is_end ? end + 1.f : -1.f, v, color.r(), color.g(), color.b(), end } );
	};
	add( false, edge ); add( true, edge ); add( false, -edge );
	add( false, -edge ); add( true, edge ); add( true, -edge );
}

void HaloRenderSystem::update()
{
	auto* shader = graphics_manager_->get_shader( "halo" );
	auto* depth  = graphics_manager_->get_depth_texture();
	if ( ! shader || ! depth ) { return; }

	const auto eye_to_world = graphics_manager_->get_frame_render_data()->data().view.inverse();
	const Vector right = Vector( 1.f, 0.f, 0.f, 0.f ) * eye_to_world;
	const Vector eye   = Vector( 0.f, 0.f, 0.f, 1.f ) * eye_to_world;
	const float  clock = time_manager_->get_total_elapsed_time();

	const auto sample_count = depth->get_multi_sample_count();

	// 芯の太さと面の幅は光ごとに違うので、同じ間をまとめて描く
	auto draw = [&] ( float core, float half_width )
	{
		if ( vertices_.empty() ) { return; }
		if ( vertex_capacity_ < vertices_.size() )
		{
			vertex_capacity_ = ( std::max )( vertices_.size(), vertex_capacity_ * 2 );
			vertex_buffer_ = graphics_manager_->create_dynamic_vertex_buffer( sizeof( HaloVertex ), vertex_capacity_ );
		}
		vertex_buffer_->update( vertices_.data(), vertices_.size() );
		shader->set_float( "core", core );
		shader->set_float( "half_width", half_width );
		shader->update();
		graphics_manager_->render_technique( "halo", [&] { shader->bind(); vertex_buffer_->draw( vertices_.size() ); } );
		vertices_.clear();
	};

	shader->set_texture_at( sample_count > 1 ? 6 : 1, depth );
	shader->set_float( "depth_sample_count", static_cast< float >( sample_count ) );

	// 深度を読むので、描いている間だけ描画先から深度を外す
	const auto screen = graphics_manager_->keep_render_target();
	graphics_manager_->set_default_render_target( false );
	graphics_manager_->set_input_layout( "sprite" );
	graphics_manager_->set_primitive_topology( core::graphics::PrimitiveTopology::TRIANGLE_LIST );

	vertices_.clear();
	float core = 0.f, half_width = 0.f;
	for ( const auto& [ id, tuple ] : get_component_list() )
	{
		const auto& halo = * std::get< HaloComponent* >( tuple );
		const auto& transform = std::get< core::ecs::TransformComponent* >( tuple )->transform;
		const Vector position = transform.get_position();
		if ( halo.power <= 0.f || position.y() < -100.f ) { continue; }    // 使っていない物は、地下に置いてある

		auto place = [&] ( const Vector& p ) { return position + transform.right() * p.x() + transform.up() * p.y() + transform.forward() * p.z(); };
		const float power = halo.power * ( 1.f - halo.pulse * ( 0.5f + 0.5f * std::sin( clock * halo.pulse_speed + position.x() + position.y() * 3.f ) ) );
		const float relative = halo.core / halo.radius, relative_width = halo.half_width / halo.radius;
		if ( std::abs( relative - core ) > 0.0001f || std::abs( relative_width - half_width ) > 0.0001f ) { draw( core, half_width ); core = relative; half_width = relative_width; }
		Vector from = place( halo.from ), to = place( halo.to );
		if ( halo.front > 0.f )
		{
			const Vector to_eye = eye - ( from + to ) * 0.5f;
			const float distance = to_eye.length();
			const Vector shift = to_eye * ( ( std::min )( halo.front, distance * 0.5f ) / ( std::max )( 0.001f, distance ) );
			from = from + shift;
			to = to + shift;
		}
		const core::Color color( halo.color.r() * power, halo.color.g() * power, halo.color.b() * power, 1.f );
		if ( halo.half_width > 0.f ) { add_halo_face_vertices( vertices_, from, to, transform.up(), halo.half_width, halo.radius, color ); }
		else                         { add_halo_vertices( vertices_, from, to, halo.radius, eye, right, color ); }
	}
	draw( core, half_width );
}

} // namespace blue_sky::ecs
