#include "OggVorbisFile.h"

#include <common/exception.h>
#include <common/serialize.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

namespace core::sound
{

OggVorbisFile::OggVorbisFile( const char* file_name )
{
	std::ifstream in( file_name, std::ios::binary );
	data_.assign( std::istreambuf_iterator< char >( in ), std::istreambuf_iterator< char >() );

	const ov_callbacks callbacks = { & OggVorbisFile::read_data, & OggVorbisFile::seek_data, nullptr, & OggVorbisFile::tell_data };
	int error = data_.empty() ? OV_EREAD : ov_open_callbacks( this, & file_, nullptr, 0, callbacks );

	if ( error != 0 )
	{
		COMMON_THROW_EXCEPTION_MESSAGE( std::string( "load ogg file \""  ) + file_name + "\", error code : " + common::serialize( error ) );
	}

	vorbis_info_ = ov_info( & file_, -1 );

	format_ = {
		.channels = vorbis_info_->channels,
		.sampling_rate = vorbis_info_->rate,
		.bit_depth = 16,
	};
}

size_t OggVorbisFile::read_data( void* to, size_t size, size_t count, void* source )
{
	auto* file = static_cast< OggVorbisFile* >( source );
	const size_t n = size > 0 ? ( std::min )( count, ( file->data_.size() - file->position_ ) / size ) : 0;
	std::memcpy( to, file->data_.data() + file->position_, n * size );
	file->position_ += n * size;
	return n;
}

int OggVorbisFile::seek_data( void* source, ogg_int64_t offset, int whence )
{
	auto* file = static_cast< OggVorbisFile* >( source );
	const ogg_int64_t base = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? static_cast< ogg_int64_t >( file->position_ ) : static_cast< ogg_int64_t >( file->data_.size() );
	const ogg_int64_t position = base + offset;
	if ( position < 0 || position > static_cast< ogg_int64_t >( file->data_.size() ) ) { return -1; }

	file->position_ = static_cast< size_t >( position );
	return 0;
}

long OggVorbisFile::tell_data( void* source )
{
	return static_cast< long >( static_cast< OggVorbisFile* >( source )->position_ );
}

OggVorbisFile::~OggVorbisFile()
{
	ov_clear( & file_ );
}

OggVorbisFile::SizeType OggVorbisFile::size() const
{
	ogg_int64_t size = ov_pcm_total( const_cast< OggVorbis_File* >( & file_ ), -1 );

	if ( size == OV_EINVAL )
	{
		COMMON_THROW_EXCEPTION;
	}

	return static_cast< SizeType >( 2 * size * vorbis_info_->channels );
}

OggVorbisFile::SizeType OggVorbisFile::size_per_sec() const
{
	return 2 * format_.sampling_rate * format_.channels;
}

OggVorbisFile::SizeType OggVorbisFile::read( void* data, SizeType size, bool loop )
{
	int bs = 0;
	SizeType read_bytes = 0;
	char* ptr = static_cast< char* >( data );

	while ( true )
	{
		long result = ov_read( & file_, ptr, size - read_bytes, 0, 2, 1, & bs );

		if ( result == 0 )
		{
			if ( int r = ov_raw_seek_lap( & file_, 0 ) != 0 )
			{
				COMMON_THROW_EXCEPTION;
			}

			if ( ! loop )
			{
				memset( ptr, 0, size - read_bytes );

				return size;
			}
		}
		else if ( result < 0 )
		{
			COMMON_THROW_EXCEPTION_MESSAGE( std::string( "ov_read returns : " ) + common::serialize( result ) );
		}

		ptr += result;
		read_bytes += result;

		if ( read_bytes >= size )
		{
			break;
		}
	}

	return read_bytes;
}

void OggVorbisFile::seek( SizeType position )
{
	if ( int r = ov_raw_seek_lap( & file_, position ) != 0 )
	{
		COMMON_THROW_EXCEPTION;
	}
}

} // namespace core::sound
