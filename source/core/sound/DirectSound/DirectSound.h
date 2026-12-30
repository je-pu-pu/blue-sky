#pragma once

#define DIRECTSOUND_VERSION 0x1000
#include <dsound.h>

namespace core::sound::direct_sound
{

class DirectSoundBuffer;

/**
 * DirectSound のラッパークラス
 *
 */
class DirectSound
{
private:
	LPDIRECTSOUND8				direct_sound_;		///< DirectSound 8
	LPDIRECTSOUNDBUFFER			primary_buffer_;	///< Primary Buffer
	LPDIRECTSOUND3DLISTENER8	listener_;			///< 3D Listener

	DSCAPS						caps_;				///< Caps
	WAVEFORMATEX				format_;			///< Wave Format	

public:
	explicit DirectSound( HWND );
	~DirectSound();
	
	DirectSoundBuffer* create_sound_buffer( const DSBUFFERDESC& ) const;

	LPDIRECTSOUND8 get_direct_sound() const { return direct_sound_; }
	LPDIRECTSOUNDBUFFER get_primary_buffer() { return primary_buffer_; }
	LPDIRECTSOUND3DLISTENER8 get_listener() const { return listener_; }

	const WAVEFORMATEX& get_format() const { return format_; }

}; // class DirectSound

} // namespace core::sound::direct_sound
