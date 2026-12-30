#include "Material.h"

#include <blue_sky/graphics/GraphicsManager.h>

#include <core/graphics/InstanceBuffer.h>
#include <core/graphics/Mesh.h>
#include <core/graphics/ShaderSlots.h>
#include <core/graphics/ShadowMap.h>

#include <algorithm>
#include <cstring>
#include <iostream>
#include <set>

namespace blue_sky::graphics
{

namespace
{

namespace texture_slot = core::graphics::shader_slot::texture;

/// 自分では結ばない画像・表（描く側がほかで結ぶ）の番号は、ここから後ろ
constexpr uint_t FIRST_SHARED_TEXTURE = texture_slot::SUN_SHADOW_NEAR;

/// 同じ理由は 1 回だけログに出す（毎フレーム出すと溢れる）
void log_once( const string_t& message )
{
	static std::set< string_t > logged;

	if ( logged.insert( message ).second )
	{
		std::cout << "[Material] " << message << std::endl;
	}
}

template< typename List >
string_t join_names( const List& list )
{
	string_t s;
	for ( const auto& i : list ) { s += ( s.empty() ? "" : "・" ) + i.name; }
	return s.empty() ? "なし" : s;
}

} // namespace

Material::Material( GraphicsManager* graphics_manager, const char_t* technique_name )
	: graphics_manager_( graphics_manager )
	, technique_name_( technique_name )
{
	setup();

	if ( const auto problem = find_problem(); ! problem.empty() )
	{
		COMMON_THROW_EXCEPTION_MESSAGE( problem );
	}
}

Material::Material( const Material& m )
	: core::graphics::Shader( m )
	, graphics_manager_( m.graphics_manager_ )
	, technique_name_( m.technique_name_ )
	, textures_( m.textures_ )
{
	setup();
	values_ = m.values_;
}

void Material::setup()
{
	single_ = make_technique( technique_name_ );

	instanced_ = make_technique( technique_name_ + "_instanced" );

	parameters_.clear();
	default_values_.clear();
	constant_buffer_.reset();

	if ( const auto* buffer = ! single_.technique ? nullptr : single_.technique->get_interface().find_constant_buffer( CONSTANT_BUFFER_NAME ) )
	{
		parameters_ = buffer->parameters;
		default_values_ = buffer->default_values;
		constant_buffer_ = graphics_manager_->create_constant_buffer( default_values_.size(), buffer->slot );
	}

	values_ = default_values_;
	is_dirty_ = true;
}

string_t Material::find_problem() const
{
	if ( ! single_.technique )
	{
		return "シェーダー（technique）" + technique_name_ + " がありません";
	}

	if ( ! single_.input_layout )
	{
		return "シェーダー " + technique_name_ + " の頂点シェーダーが読む物に、ちょうど合う頂点の並びがありません（Direct3D11::create_default_input_layout）";
	}

	return { };
}

Material::Technique Material::make_technique( const string_t& name ) const
{
	Technique t;
	t.technique = graphics_manager_->get_effect_technique( name.c_str() );

	if ( ! t.technique )
	{
		return t;
	}

	const auto& interface = t.technique->get_interface();
	t.input_layout = graphics_manager_->find_input_layout( t.technique );

	for ( const auto& buffer : interface.constant_buffers )
	{
		if ( buffer.name == CONSTANT_BUFFER_NAME )
		{
			t.value_stages = buffer.stages;
		}
		else if ( graphics_manager_->is_shared_constant_buffer( buffer.slot ) )
		{
			t.shared_buffers.push_back( buffer );
		}
	}

	for ( const auto& texture : interface.textures )
	{
		if ( texture.name == "paper_texture" )
		{
			t.uses_paper = true;
		}
		else if ( texture.name == "shadow_texture" )
		{
			t.uses_shadow_map = true;
		}
		else if ( texture.slot < FIRST_SHARED_TEXTURE )
		{
			t.textures.push_back( texture );
		}
	}

	return t;
}

void Material::reload()
{
	const auto old_parameters = parameters_;
	const auto old_values = values_;

	setup();

	// 書きかけのシェーダーを読んでも落とさない。直して読み直すまで描かない
	if ( const auto problem = find_problem(); ! problem.empty() )
	{
		std::cout << "[Material] " << problem << std::endl;
	}

	for ( const auto& p : parameters_ )
	{
		for ( const auto& old : old_parameters )
		{
			if ( old.name == p.name && old.is_int == p.is_int && old.component_count == p.component_count )
			{
				std::memcpy( & values_[ p.offset ], & old_values[ old.offset ], sizeof( float_t ) * p.component_count );
			}
		}
	}
}

const std::uint8_t* Material::find_value( const char_t* name, bool is_int, int component_count ) const
{
	const auto i = std::ranges::find( parameters_, name, & core::graphics::ShaderParameter::name );

	if ( i == parameters_.end() )
	{
		log_once( technique_name_ + " に " + name + " という値はありません（使える値 : " + join_names( parameters_ ) + "）" );
		return nullptr;
	}

	if ( i->is_int != is_int || i->component_count > component_count || ( component_count == 1 ) != ( i->component_count == 1 ) )
	{
		log_once( technique_name_ + " の " + name + " は、渡した値と型が違います（シェーダーでは " + ( i->is_int ? "int" : "float" ) + std::to_string( i->component_count ) + "）" );
		return nullptr;
	}

	return & values_[ i->offset ];
}

std::uint8_t* Material::find_value( const char_t* name, bool is_int, int component_count )
{
	return const_cast< std::uint8_t* >( std::as_const( *this ).find_value( name, is_int, component_count ) );
}

void Material::reset_parameter( const char_t* name )
{
	for ( const auto& p : parameters_ )
	{
		if ( p.name == name )
		{
			std::memcpy( & values_[ p.offset ], & default_values_[ p.offset ], sizeof( float_t ) * p.component_count );
			is_dirty_ = true;
		}
	}
}

int_t Material::get_int( const char_t* name ) const
{
	int_t value = 0;
	if ( const auto* p = find_value( name, true, 1 ) ) { std::memcpy( & value, p, sizeof( value ) ); }
	return value;
}

void Material::set_int( const char_t* name, int_t value )
{
	if ( auto* p = find_value( name, true, 1 ) ) { std::memcpy( p, & value, sizeof( value ) ); is_dirty_ = true; }
}

float_t Material::get_float( const char_t* name ) const
{
	float_t value = 0.f;
	if ( const auto* p = find_value( name, false, 1 ) ) { std::memcpy( & value, p, sizeof( value ) ); }
	return value;
}

void Material::set_float( const char_t* name, float_t value )
{
	if ( auto* p = find_value( name, false, 1 ) ) { std::memcpy( p, & value, sizeof( value ) ); is_dirty_ = true; }
}

namespace
{

/// 値を 4 つまで読み書きする（シェーダーの側が float2・float3 なら、その数だけ）
int get_component_count( const core::graphics::Shader::ParameterList& list, const char_t* name )
{
	return std::ranges::find( list, name, & core::graphics::ShaderParameter::name )->component_count;
}

} // namespace

Material::Vector Material::get_vector( const char_t* name ) const
{
	float_t v[ 4 ] = { };
	if ( const auto* p = find_value( name, false, 4 ) ) { std::memcpy( v, p, sizeof( float_t ) * get_component_count( parameters_, name ) ); }
	return Vector( v[ 0 ], v[ 1 ], v[ 2 ], v[ 3 ] );
}

void Material::set_vector( const char_t* name, const Vector& value )
{
	const float_t v[ 4 ] = { value.x(), value.y(), value.z(), value.w() };
	if ( auto* p = find_value( name, false, 4 ) ) { std::memcpy( p, v, sizeof( float_t ) * get_component_count( parameters_, name ) ); is_dirty_ = true; }
}

Material::Color Material::get_color( const char_t* name ) const
{
	float_t v[ 4 ] = { 0.f, 0.f, 0.f, 1.f };
	if ( const auto* p = find_value( name, false, 4 ) ) { std::memcpy( v, p, sizeof( float_t ) * get_component_count( parameters_, name ) ); }
	return Color( v[ 0 ], v[ 1 ], v[ 2 ], v[ 3 ] );
}

void Material::set_color( const char_t* name, const Color& value )
{
	const float_t v[ 4 ] = { value.r(), value.g(), value.b(), value.a() };
	if ( auto* p = find_value( name, false, 4 ) ) { std::memcpy( p, v, sizeof( float_t ) * get_component_count( parameters_, name ) ); is_dirty_ = true; }
}

Material::Texture* Material::get_texture_at( uint_t n ) const
{
	return n < textures_.size() ? textures_[ n ].get( * graphics_manager_ ) : nullptr;
}

void Material::set_texture_at( uint_t n, Texture* t )
{
	if ( n >= textures_.size() )
	{
		textures_.resize( n + 1 );
	}

	textures_[ n ].set( * graphics_manager_, t );
}

void Material::set_texture( const char_t* name, Texture* t )
{
	for ( const auto& texture : single_.textures )
	{
		if ( texture.name == name )
		{
			set_texture_at( texture.slot, t );
			return;
		}
	}

	log_once( technique_name_ + " に " + name + " という画像はありません（使える画像 : " + join_names( single_.textures ) + "）" );
}

Material::Texture* Material::load_texture_from_file( const char_t* file_path )
{
	return graphics_manager_->load_texture( file_path );
}

bool Material::is_texture_lost() const
{
	for ( const auto& t : textures_ )
	{
		if ( t.is_lost( * graphics_manager_ ) )
		{
			if ( ! texture_lost_logged_ )
			{
				texture_lost_logged_ = true;
				std::cout << "[Material] " << technique_name_ << " : 設定した画像が解放されたので描きません" << std::endl;
			}

			return true;
		}
	}

	return false;
}

/**
 * technique が読むものだけを、読む段階にだけ結ぶ
 */
void Material::bind( const Technique& t ) const
{
	for ( const auto& buffer : t.shared_buffers )
	{
		if ( const auto* b = graphics_manager_->get_shared_constant_buffer( buffer.slot ) )
		{
			b->bind( buffer.stages );
		}
	}

	if ( constant_buffer_ )
	{
		if ( is_dirty_ )
		{
			constant_buffer_->update( values_.data() );
			is_dirty_ = false;
		}

		constant_buffer_->bind( t.value_stages );
	}

	for ( const auto& texture : t.textures )
	{
		// 渡していない画像は白にする（前に描いた物の画像を残さない）
		const auto* image = get_texture_at( texture.slot );

		if ( ! image && texture.is_plain_image )
		{
			image = graphics_manager_->get_white_texture();
		}

		if ( image )
		{
			image->bind( texture.stages, texture.slot );
		}
	}

	if ( t.uses_paper )
	{
		graphics_manager_->bind_paper_texture();
	}

	if ( t.uses_shadow_map )
	{
		if ( const auto* shadow_map = graphics_manager_->get_shadow_map() ) { shadow_map->bind_to_render_scene(); }
	}
}

void Material::render_with( const Technique& t, const std::function< void() >& draw ) const
{
	if ( ! t.technique || ! t.input_layout || is_texture_lost() )
	{
		return;
	}

	graphics_manager_->set_input_layout( t.input_layout );
	graphics_manager_->set_primitive_topology( t.technique->get_interface().topology );
	graphics_manager_->render_technique( t.technique, [&] { bind( t ); draw(); } );
}

void Material::render( const Mesh* mesh, uint_t n ) const
{
	render_with( single_, [&] { mesh->render( n ); } );
}

bool Material::can_render_instanced() const
{
	return instanced_.technique && instanced_.technique->get_interface().uses_texture_slot( texture_slot::INSTANCE );
}

void Material::render_instanced( const Mesh* mesh, uint_t n, uint_t instance_count, const core::graphics::InstanceBuffer* instance_buffer ) const
{
	render_with( instanced_, [&]
	{
		mesh->bind();
		instance_buffer->bind_to_vs();
		mesh->render_instanced( n, instance_count );
	} );
}

bool Material::can_render_object_instances() const
{
	return instanced_.technique && instanced_.technique->get_interface().uses_texture_slot( texture_slot::OBJECT_INSTANCE );
}

void Material::render_object_instances( const Mesh* mesh, uint_t n, uint_t instance_count ) const
{
	render_with( instanced_, [&] { mesh->render_instanced( n, instance_count ); } );
}

} // namespace blue_sky::graphics
