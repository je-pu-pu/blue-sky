#include "LabScript.h"

#include <algorithm>
#include <regex>

namespace blue_sky::lab
{

namespace
{

constexpr auto CALL_LIMIT = std::chrono::seconds( 2 );
constexpr int COUNT_INTERVAL = 100000;		///< この数の命令ごとに、時間切れかを調べる

/// Lua の中から、自分を持つ LabScript を引くための印
int SELF_KEY = 0;

LabScript* get_self( lua_State* state )
{
	lua_rawgetp( state, LUA_REGISTRYINDEX, & SELF_KEY );
	auto* self = static_cast< LabScript* >( lua_touserdata( state, -1 ) );
	lua_pop( state, 1 );
	return self;
}

/// 調整する値を、main.lua に書いた順に並べるための位置
std::size_t find_position( const string_t& source, const string_t& name )
{
	std::smatch match;
	const auto begin = std::min( source.find( "params" ), source.size() );
	const auto first = source.cbegin() + static_cast< std::ptrdiff_t >( begin );

	return std::regex_search( first, source.cend(), match, std::regex( "\\b" + name + "\\s*=" ) ) ? begin + match.position() : source.size();
}

} // namespace

LabScript::LabScript( const string_t& source, const string_t& chunk_name, const Bind& bind )
	: lua_( std::make_unique< sol::state >() )
	, title_( find_title( source ) )
{
	try
	{
		run( source, chunk_name, bind );
	}
	catch ( const std::exception& e )
	{
		error_ = e.what();
	}
}

void LabScript::run( const string_t& source, const string_t& chunk_name, const Bind& bind )
{
	lua_->open_libraries( sol::lib::base, sol::lib::math, sol::lib::table, sol::lib::string );

	lua_pushlightuserdata( * lua_, this );
	lua_rawsetp( * lua_, LUA_REGISTRYINDEX, & SELF_KEY );
	lua_sethook( * lua_, & LabScript::on_count, LUA_MASKCOUNT, COUNT_INTERVAL );

	if ( bind )
	{
		bind( * lua_ );
	}

	// 先頭の @ は「ファイルの名前」の印（誤りが「main.lua:12: …」と出る）
	sol::load_result chunk = lua_->load( source, "@" + chunk_name );

	if ( ! chunk.valid() )
	{
		error_ = chunk.get< sol::error >().what();
		return;
	}

	call_limit_ = std::chrono::steady_clock::now() + CALL_LIMIT;

	if ( ! check( sol::protected_function( chunk.get< sol::function >(), sol::make_object( * lua_, & LabScript::on_error ) )() ) )
	{
		return;
	}

	read_parameters( source );
	write_parameters();
}

/// 誤りの文に、main.lua の行が無ければ足す（C++ の関数が投げた例外には、行が付かない）
int LabScript::on_error( lua_State* state )
{
	string_t message = lua_tostring( state, 1 ) ? lua_tostring( state, 1 ) : "（理由の分からない誤り）";

	lua_Debug at { };

	for ( int level = 0; lua_getstack( state, level, & at ); level++ )
	{
		lua_getinfo( state, "Sl", & at );

		if ( at.currentline > 0 )
		{
			const string_t place = string_t( at.short_src ) + ":" + std::to_string( at.currentline ) + ": ";

			if ( message.find( at.short_src ) == string_t::npos )
			{
				message = place + message;
			}

			break;
		}
	}

	lua_pushstring( state, message.c_str() );
	return 1;
}

void LabScript::on_count( lua_State* state, lua_Debug* )
{
	if ( const auto* self = get_self( state ); self && std::chrono::steady_clock::now() > self->call_limit_ )
	{
		luaL_error( state, "終わらない繰り返しがあるようなので止めました" );
	}
}

void LabScript::read_parameters( const string_t& source )
{
	const sol::object params = ( * lua_ )[ "params" ];

	if ( ! params.valid() || params.is< sol::nil_t >() )
	{
		params_ = lua_->create_named_table( "params" );
		return;
	}

	if ( params.get_type() != sol::type::table )
	{
		throw std::runtime_error( "params は { 名前 = { \"表示\", 最小, 最大, 初期値 } } の形で書いてください" );
	}

	params_ = params.as< sol::table >();

	for ( const auto& [ key, value ] : params_ )
	{
		Parameter p;
		p.name = key.get_type() == sol::type::string ? key.as< string_t >() : "";

		if ( p.name.empty() || value.get_type() != sol::type::table || ! read_parameter( value.as< sol::table >(), p ) )
		{
			throw std::runtime_error( "params の " + ( p.name.empty() ? "名前の無い値" : p.name ) + " は、{ \"表示\", 最小, 最大, 初期値 }・{ \"表示\", true }・{ \"表示\", { \"選ぶもの\", ... }, \"初期値\" }・{ \"表示\" } のどれかの形で書いてください" );
		}

		p.value = p.default_value;
		parameters_.push_back( p );
	}

	std::ranges::sort( parameters_, { }, [&] ( const Parameter& p ) { return find_position( source, p.name ); } );
}

/// 値 1 つの書き方（{ "表示", … }）を読む。決まった形でなければ false
bool LabScript::read_parameter( const sol::table& t, Parameter& p )
{
	const auto type = [&] ( int n ) { return t[ n ].get_type(); };

	if ( type( 1 ) != sol::type::string )
	{
		return false;
	}

	p.label = t[ 1 ].get< string_t >();

	switch ( type( 2 ) )
	{
		case sol::type::none:
		case sol::type::lua_nil:
			p.kind = Parameter::Kind::BUTTON;
			return true;

		case sol::type::boolean:
			p.kind = Parameter::Kind::FLAG;
			p.default_value = t[ 2 ].get< bool >() ? 1.f : 0.f;
			return true;

		case sol::type::number:
			if ( type( 3 ) != sol::type::number || type( 4 ) != sol::type::number ) { return false; }
			p.min = t[ 2 ].get< float_t >();
			p.max = t[ 3 ].get< float_t >();
			p.default_value = t[ 4 ].get< float_t >();
			return true;

		case sol::type::table:
		{
			const sol::table choices = t[ 2 ];

			for ( size_t n = 1; n <= choices.size(); n++ )
			{
				if ( choices[ n ].get_type() != sol::type::string ) { return false; }
				p.choices.push_back( choices[ n ].get< string_t >() );
			}

			p.kind = Parameter::Kind::CHOICE;

			if ( type( 3 ) == sol::type::string )
			{
				p.default_value = static_cast< float_t >( std::ranges::find( p.choices, t[ 3 ].get< string_t >() ) - p.choices.begin() );
			}

			return p.default_value < p.choices.size();		// 一覧が空・初期値が一覧に無い
		}

		default:
			return false;
	}
}

/// 今の値を、Lua の params に写す
void LabScript::write_parameters()
{
	for ( const auto& p : parameters_ )
	{
		switch ( p.kind )
		{
			case Parameter::Kind::NUMBER: params_[ p.name ] = p.value; break;
			case Parameter::Kind::CHOICE: params_[ p.name ] = p.choices[ static_cast< size_t >( p.value ) ]; break;
			case Parameter::Kind::FLAG:
			case Parameter::Kind::BUTTON: params_[ p.name ] = p.value != 0.f; break;
		}
	}
}

bool LabScript::check( const sol::protected_function_result& result )
{
	if ( ! result.valid() )
	{
		error_ = result.get< sol::error >().what();
	}

	return error_.empty();
}

template< typename ... Args >
bool LabScript::call( const char_t* function_name, Args ... args )
{
	if ( ! error_.empty() )
	{
		return false;
	}

	const sol::object function = ( * lua_ )[ function_name ];

	if ( function.get_type() != sol::type::function )
	{
		return true;	// 書いていなければ、することが無い
	}

	call_limit_ = std::chrono::steady_clock::now() + CALL_LIMIT;

	return check( sol::protected_function( function, sol::make_object( * lua_, & LabScript::on_error ) )( args ... ) );
}

void LabScript::setup()
{
	write_parameters();
	call( "setup" );
}

void LabScript::update( float_t delta_time )
{
	write_parameters();
	call( "update", delta_time );

	for ( auto& p : parameters_ )
	{
		if ( p.kind == Parameter::Kind::BUTTON ) { p.value = 0.f; }		// 押したことは、1 回だけ伝える
	}
}

void LabScript::inherit_values( const std::vector< Parameter >& old_parameters )
{
	for ( auto& p : parameters_ )
	{
		for ( const auto& old : old_parameters )
		{
			if ( old.name == p.name && old.kind == p.kind && old.choices == p.choices && old.min == p.min && old.max == p.max && old.default_value == p.default_value )
			{
				p.value = old.value;
			}
		}
	}
}

string_t LabScript::find_title( const string_t& source )
{
	static const std::regex pattern( R"RX((?:^|\n)\s*title\s*=\s*"([^"]*)")RX" );
	std::smatch match;

	return std::regex_search( source, match, pattern ) ? match[ 1 ].str() : string_t();
}

} // namespace blue_sky::lab
