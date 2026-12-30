#include "ChaseSoundFile.h"

#include <toml++/toml.hpp>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <sstream>

namespace blue_sky::chase_stage
{

core::sound::DistanceModel SoundFile::get( const std::string& kind ) const
{
	const auto i = kinds.find( kind );
	return i == kinds.end() ? core::sound::DistanceModel() : i->second;
}

SoundFile parse_sound_file( const std::string& text, const std::string& file_name )
{
	SoundFile file;
	auto warn = [&] ( const toml::source_region& at, const std::string& message ) { file.warnings.push_back( file_name + ":" + std::to_string( at.begin.line ) + ": " + message ); };

	toml::table root;
	try { root = toml::parse( text, file_name ); }
	catch ( const toml::parse_error& e )
	{
		warn( e.source(), "TOML の文法の誤り : " + std::string( e.description() ) );
		return file;
	}

	for ( const auto& [ key, node ] : root )
	{
		const std::string kind( key.str() );
		const auto* table = node.as_table();

		if ( ! table || std::find( std::begin( SOUND_KINDS ), std::end( SOUND_KINDS ), kind ) == std::end( SOUND_KINDS ) )
		{
			warn( node.source(), "知らない音の種類です : " + kind );
			continue;
		}

		for ( const auto& [ name, value ] : * table )
		{
			if ( name != "full" && name != "silent" && name != "air" ) { warn( value.source(), kind + " の知らない項目です : " + std::string( name.str() ) ); }
		}

		const auto full = ( * table )[ "full" ].value< float >(), silent = ( * table )[ "silent" ].value< float >();
		const float air = ( * table )[ "air" ].value_or( 0.f );

		if ( ! full || ! silent || * full <= 0.f || * silent <= * full || air < 0.f || air > 1.f )
		{
			warn( node.source(), kind + " の書き方が違います（0 < full < silent、air は 0〜1）" );
			continue;
		}

		file.kinds[ kind ] = { * full, * silent, air, true };
	}

	for ( const char* kind : SOUND_KINDS )
	{
		if ( ! file.kinds.contains( kind ) ) { file.warnings.push_back( file_name + ": " + kind + " が決まっていないので、既定の届き方で鳴らします" ); }
	}

	return file;
}

SoundFile load_sound_file( const std::string& file_name )
{
	std::ifstream in( file_name, std::ios::binary );

	if ( ! in.good() )
	{
		SoundFile file;
		file.warnings.push_back( "音の届き方のファイル \"" + file_name + "\" を開けません。全部を既定の届き方で鳴らします" );
		return file;
	}

	std::stringstream ss;
	ss << in.rdbuf();
	return parse_sound_file( ss.str(), file_name );
}

} // namespace blue_sky::chase_stage
