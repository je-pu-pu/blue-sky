#pragma once

#include <core/sound/SoundManager.h>
#include <core/sound/SoundEngine.h>
#include <core/sound/SoundBuffer.h>
#include <core/sound/Sound.h>
#include <game/SoundFormat.h>

#include <filesystem>
#include <vector>

// 音の出力の機器を使わない偽物（SoundManager に渡す）。鳴っているかは Sound::is_playing、鳴らした回数は FakeSoundBuffer::play_count で見る

/// メモリに取るだけのバッファ（生きている数・作った数を数える。音が解放されるとバッファも解放される）
class FakeSoundBuffer : public core::sound::SoundBuffer
{
public:
	static inline int alive = 0;
	static inline int created = 0;
	static inline int play_count = 0;		///< 鳴らした回数（全部の音の合計）
	static inline float last_muffle = 0.f;		///< 最後に決められたこもり
	static inline core::sound::DistanceModel last_model;	///< 最後に決められた届き方
	static inline core::Vector3 last_position;	///< 最後に決められた音の位置

private:
	std::vector< unsigned char > data_;
	bool is_playing_ = false;
	float volume_ = 1.f;

public:
	explicit FakeSoundBuffer( size_t size ) : data_( size ) { alive++; created++; }
	~FakeSoundBuffer() override { alive--; }

	void init_3d_sound( const core::sound::DistanceModel& model ) override { last_model = model; }

	void* lock( size_t offset = 0, size_t = 0 ) override { return data_.data() + offset; }
	void unlock() override { }

	void set_3d_position( const core::Vector3& p ) override { last_position = p; }
	void set_3d_velocity( const core::Vector3& ) override { }

	void set_muffle( float muffle ) override { last_muffle = muffle; }

	float get_volume() const override { return volume_; }
	void set_volume( float v ) override { volume_ = v; }

	float get_speed() const override { return 1.f; }
	void set_speed( float ) override { }

	void play( bool ) override { is_playing_ = true; play_count++; }
	bool is_playing() const override { return is_playing_; }
	void stop() override { is_playing_ = false; }

	size_t get_size() const override { return data_.size(); }
	size_t get_current_position() const override { return 0; }
};

/// バッファを作るだけのエンジン
class FakeSoundEngine : public core::sound::SoundEngine
{
	SoundFormat format_ { 2, 44100, 16 };

public:
	void set_volume( float ) override { }

	SoundBuffer* create_sound_buffer( bool, bool, size_t size, const SoundFormat& ) override { return new FakeSoundBuffer( size ); }

	void set_listener_position( const core::Vector3& ) override { }
	void set_listener_velocity( const core::Vector3& ) override { }
	void set_listener_orientation( const core::Vector3&, const core::Vector3& ) override { }
	void commit() override { }

	const SoundFormat& get_format() const override { return format_; }

	void add_sound_filter( SoundFilter* ) override { }
	void clear_sound_filter_list() override { }

	MidiSynthesizer* get_midi_synthesizer() override { return nullptr; }
};

/// SoundManager は作業ディレクトリ（source/）からの相対の場所で音を読むので、テストの間だけ移る
struct CurrentPathScope
{
	std::filesystem::path previous = std::filesystem::current_path();
	CurrentPathScope() { std::filesystem::current_path( std::filesystem::path( __FILE__ ).parent_path() / "../.." ); }
	~CurrentPathScope() { std::filesystem::current_path( previous ); }
};
