#include "LabObject.h"
#include "ClonedResources.h"

#include <blue_sky/ecs/component/AnimationComponent.h>
#include <blue_sky/ecs/component/ObjectRenderComponent.h>
#include <blue_sky/ecs/component/VertexListComponent.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/ecs/EntityManager.h>
#include <core/ecs/component/TransformComponent.h>
#include <core/graphics/EffectTechnique.h>
#include <core/graphics/Shader.h>

#include <common/math.h>

#include <boost/algorithm/string/join.hpp>

#include <algorithm>
#include <stdexcept>

namespace blue_sky
{

namespace
{

constexpr int MAX_POINT_CUBE_SIDE = 200;

Quaternion make_rotation( float_t x, float_t y, float_t z )
{
	return Quaternion::from_yaw_pitch_roll( math::degree_to_radian( y ), math::degree_to_radian( x ), math::degree_to_radian( z ) );
}

} // namespace

LabObject::LabObject( graphics::GraphicsManager* g, core::ecs::EntityManager* e, ClonedResources* r, core::ecs::EntityId id, SetLabel set_label )
	: graphics_manager_( g ), entity_manager_( e ), resources_( r ), id_( id ), set_label_( std::move( set_label ) )
{
}

void LabObject::bind( sol::state& lua )
{
	lua.new_usertype< LabObject >( "Object", sol::no_constructor,
		"set_position", & LabObject::set_position,
		"move", & LabObject::move,
		"set_rotation", & LabObject::set_rotation,
		"rotate", & LabObject::rotate,
		"set_visible", & LabObject::set_visible,
		"set_label", & LabObject::set_label,
		"set_shader", & LabObject::set_shader,
		"set", & LabObject::set,
		"set_texture", & LabObject::set_texture,
		"play_animation", & LabObject::play_animation,
		"set_lines", & LabObject::set_lines,
		"add_point", & LabObject::add_point,
		"add_point_cube", & LabObject::add_point_cube,
		"erase_points", & LabObject::erase_points,
		"clear_points", & LabObject::clear_points,
		"point_count", & LabObject::point_count
	);
}

/// 物のコンポーネントを引く（付いていなければ nullptr）
template< typename Component >
Component* LabObject::find() const
{
	auto* entity = entity_manager_->find( id_ );

	if ( ! entity )
	{
		throw std::runtime_error( "もう片付けた物です" );
	}

	return entity->get_component< Component >();
}

Transform& LabObject::transform() const
{
	return find< core::ecs::TransformComponent >()->transform;
}

ecs::VertexListComponent& LabObject::vertex_list( const char_t* function_name ) const
{
	auto* list = find< ecs::VertexListComponent >();

	const bool is_line_function = string_t( function_name ) == "set_lines";
	const auto& layout = is_line_function ? ecs::VertexListComponent::LINE : ecs::VertexListComponent::POINT;

	if ( ! list || list->layout.name != string_t( layout.name ) )
	{
		throw std::runtime_error( string_t( function_name ) + " は、" + ( is_line_function ? "add_lines" : "add_points" ) + " で作った物にだけ使えます" );
	}

	return * list;
}

/// 物を描くシェーダー（モデルなら、面のまとまりの数だけ）
std::vector< core::graphics::Shader* > LabObject::get_shaders() const
{
	if ( const auto* list = find< ecs::VertexListComponent >() )
	{
		return { graphics_manager_->resolve_shader( list->shader ) };
	}

	auto* model = graphics_manager_->resolve_model( find< ecs::ObjectRenderComponent >()->model );
	std::vector< core::graphics::Shader* > shaders;

	for ( size_t n = 0; n < model->get_shader_count(); n++ )
	{
		shaders.push_back( model->get_shader_at( n ) );
	}

	return shaders;
}

core::graphics::Shader* LabObject::clone_shader( const string_t& name ) const
{
	const auto* original = graphics_manager_->find_shader( name.c_str() );

	if ( ! original )
	{
		throw std::runtime_error( "シェーダー " + name + " がありません（.fx の TECHNIQUE に書いた名前を渡してください）" );
	}

	auto* shader = graphics_manager_->clone_shader( original );
	resources_->add( shader );

	return shader;
}

void LabObject::set_position( float_t x, float_t y, float_t z ) { transform().set_position( Vector( x, y, z ) ); }
void LabObject::move( float_t x, float_t y, float_t z ) { transform().set_position( transform().get_position() + Vector( x, y, z, 0.f ) ); }
void LabObject::set_rotation( float_t x, float_t y, float_t z ) { transform().set_rotation( make_rotation( x, y, z ) ); }
void LabObject::rotate( float_t x, float_t y, float_t z ) { transform().set_rotation( transform().get_rotation() * make_rotation( x, y, z ) ); }
void LabObject::set_transform( const Vector& position, const Quaternion& rotation ) { transform().set_position( position ); transform().set_rotation( rotation ); }
void LabObject::set_label( const string_t& text ) { set_label_( id_, text ); }

void LabObject::set_visible( bool v )
{
	if ( auto* list = find< ecs::VertexListComponent >() )
	{
		list->is_visible = v;
		return;
	}

	auto* render = find< ecs::ObjectRenderComponent >();
	render->is_visible = render->is_mesh_visible = v;
}

void LabObject::set_shader( const string_t& look, sol::optional< int > group )
{
	if ( auto* list = find< ecs::VertexListComponent >() )
	{
		// 頂点の並びが違うシェーダーで描くと、形が壊れる
		const auto* technique = graphics_manager_->get_effect_technique( look.c_str() );

		if ( technique && graphics_manager_->find_input_layout( technique ) != graphics_manager_->get_input_layout( list->layout.name ) )
		{
			throw std::runtime_error( "シェーダー " + look + " は、読む頂点の値が違うので、この物には使えません" );
		}

		const auto* old = graphics_manager_->resolve_shader( list->shader );
		auto* shader = clone_shader( look );

		if ( old && ! shader->get_texture_at( 0 ) )
		{
			shader->set_texture_at( 0, old->get_texture_at( 0 ) );
		}

		list->shader = graphics_manager_->get_shader_handle_of( shader );
		return;
	}

	auto* model = graphics_manager_->resolve_model( find< ecs::ObjectRenderComponent >()->model );
	const int group_count = static_cast< int >( model->get_shader_count() );

	if ( group && ( * group < 1 || * group > group_count ) )
	{
		throw std::runtime_error( "面のまとまりは 1 から " + std::to_string( group_count ) + " までです" );
	}

	for ( int n = group ? * group - 1 : 0; n < ( group ? * group : group_count ); n++ )
	{
		auto* shader = clone_shader( model->get_shader_name( look ) );

		if ( ! shader->get_texture_at( 0 ) )
		{
			shader->set_texture_at( 0, model->get_shader_at( n )->get_texture_at( 0 ) );
		}

		model->set_shader_at( n, shader );
	}
}

void LabObject::set( const string_t& name, float_t x, sol::optional< float_t > y, sol::optional< float_t > z, sol::optional< float_t > w )
{
	bool is_found = false;
	string_t names;

	for ( auto* shader : get_shaders() )
	{
		for ( const auto& p : shader->get_parameter_list() )
		{
			names += ( names.empty() ? "" : "・" ) + p.name;

			if ( p.name != name )
			{
				continue;
			}

			is_found = true;

			if ( p.is_int ) { shader->set_int( name.c_str(), static_cast< int_t >( x ) ); }
			else if ( p.component_count == 1 ) { shader->set_float( name.c_str(), x ); }
			else { shader->set_vector( name.c_str(), Vector( x, y.value_or( 0.f ), z.value_or( 0.f ), w.value_or( 1.f ) ) ); }
		}
	}

	if ( ! is_found )
	{
		throw std::runtime_error( "シェーダーに " + name + " という値はありません（使える値 : " + ( names.empty() ? "なし" : names ) + "）" );
	}
}

void LabObject::set_texture( const string_t& name, const string_t& path )
{
	auto* texture = graphics_manager_->load_texture( path.c_str() );

	if ( ! texture )
	{
		throw std::runtime_error( "画像 " + path + " を読めません" );
	}

	for ( auto* shader : get_shaders() )
	{
		shader->set_texture( name.c_str(), texture );
	}
}

void LabObject::play_animation( const string_t& name, sol::optional< float_t > speed )
{
	const auto* animation = find< ecs::AnimationComponent >();

	if ( ! animation )
	{
		throw std::runtime_error( "この物には動きがありません" );
	}

	const auto* set = animation->player->get_skinning_animation_set();

	if ( ! set->get_skinning_animation( name.c_str() ) )
	{
		throw std::runtime_error( "動き " + name + " がありません（使える名前 : " + boost::algorithm::join( set->get_skinning_animation_names(), "・" ) + "）" );
	}

	animation->player->play( name.c_str(), false, true );
	animation->player->set_speed( speed.value_or( 1.f ) );
}

void LabObject::set_lines( const sol::table& points )
{
	auto& list = vertex_list( "set_lines" );

	if ( points.size() % 2 != 0 )
	{
		throw std::runtime_error( "線の点は、2 つずつ（始まりと終わり）渡してください" );
	}

	list.vertices.clear();
	list.is_changed = true;

	for ( size_t n = 1; n <= points.size(); n++ )
	{
		const sol::optional< sol::table > p = points[ n ];

		for ( int i = 1; i <= 6; i++ )
		{
			const auto value = p ? p->get< sol::optional< float_t > >( i ) : sol::nullopt;

			if ( ! value )
			{
				throw std::runtime_error( "線の " + std::to_string( n ) + " 番目の点は、{ x, y, z, r, g, b } の形で書いてください" );
			}

			list.vertices.push_back( * value );
		}

		list.vertices.push_back( 1.f );		// 不透明
	}
}

void LabObject::add_point( float_t x, float_t y, float_t z, float_t size, float_t r, float_t g, float_t b )
{
	auto& list = vertex_list( "add_point" );
	list.vertices.insert( list.vertices.end(), { x, y, z, size, r, g, b, 1.f } );
	list.is_changed = true;
}

void LabObject::add_point_cube( int side_count, float_t size )
{
	auto& list = vertex_list( "add_point_cube" );

	if ( side_count < 1 || side_count > MAX_POINT_CUBE_SIDE )
	{
		throw std::runtime_error( "1 辺の点の数は 1 から " + std::to_string( MAX_POINT_CUBE_SIDE ) + " までです" );
	}

	const size_t n = side_count;
	list.vertices.reserve( list.vertices.size() + n * n * n * list.layout.float_count );

	const auto is_edge = [n] ( size_t i ) { return i == 0 || i == n - 1; };

	for ( size_t z = 0; z < n; z++ )
	{
		for ( size_t y = 0; y < n; y++ )
		{
			for ( size_t x = 0; x < n; x++ )
			{
				const float_t r = x / static_cast< float_t >( n ), g = y / static_cast< float_t >( n ), b = z / static_cast< float_t >( n );
				const float_t shade = is_edge( x ) + is_edge( y ) + is_edge( z ) >= 2 ? 0.25f : 1.f;		// 立方体の辺

				list.vertices.insert( list.vertices.end(), { r * 2.f - 1.f, g * 2.f - 1.f, b * 2.f - 1.f, size, r * shade, g * shade, b * shade, 1.f } );
			}
		}
	}

	list.is_changed = true;
}

void LabObject::erase_points( float_t x, float_t y, float_t z, float_t radius )
{
	auto& list = vertex_list( "erase_points" );
	auto& v = list.vertices;
	const size_t step = list.layout.float_count;
	size_t end = 0;

	for ( size_t n = 0; n < v.size(); n += step )
	{
		const float_t dx = v[ n ] - x, dy = v[ n + 1 ] - y, dz = v[ n + 2 ] - z;

		if ( dx * dx + dy * dy + dz * dz >= radius * radius )
		{
			if ( end != n ) { std::copy_n( v.begin() + n, step, v.begin() + end ); }
			end += step;
		}
	}

	list.is_changed |= end != v.size();
	v.resize( end );
}

void LabObject::clear_points()
{
	auto& list = vertex_list( "clear_points" );
	list.vertices.clear();
	list.is_changed = true;
}

size_t LabObject::point_count() const
{
	return vertex_list( "point_count" ).get_vertex_count();
}

} // namespace blue_sky
