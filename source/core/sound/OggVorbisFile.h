#pragma once

#include <game/SoundFile.h>
#include <game/SoundFormat.h>

#include <vorbis/vorbisfile.h>
#include <windows.h>

#include <vector>

namespace core::sound
{

/**
 * Ogg Vorbis のファイル。中身をまとめて読み込んでから、少しずつ音に戻す
 */
class OggVorbisFile : public game::SoundFile
{
private:
	std::vector< char >	data_;			///< ファイルの中身。開いたままのファイルは 512 個までなので、読んだら閉じる（音の多いシーンで足りなくなった）
	size_t			position_ = 0;
	OggVorbis_File	file_;
	vorbis_info*	vorbis_info_;

	SoundFormat format_;

	static size_t read_data( void* to, size_t size, size_t count, void* source );
	static int seek_data( void* source, ogg_int64_t offset, int whence );
	static long tell_data( void* source );

public:
	explicit OggVorbisFile( const char* );
	~OggVorbisFile();

	OggVorbisFile( const OggVorbisFile& ) = delete;
	OggVorbisFile& operator = ( const OggVorbisFile& ) = delete;
	
	SizeType size() const override;
	SizeType size_per_sec() const override;

	SizeType read( void*, SizeType, bool = false ) override;
	void seek( SizeType );

	const SoundFormat& format() const override { return format_; }

}; // class OggVorbisFile

} // namespace core::sound
