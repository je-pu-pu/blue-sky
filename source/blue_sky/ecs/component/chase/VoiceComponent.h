#pragma once

#include <core/ecs/Component.h>
#include <core/type.h>

#include <cstddef>

namespace blue_sky::ecs
{

/**
 * 敵の声と、敵ごとに分けた音
 *
 * 同じ名前の音は 1 つしか鳴らないので、敵ごとに「名前-番号」の別の音として読んである
 */
struct VoiceComponent : public core::ecs::Component
{
	std::size_t index = 0;				///< 音の名前に付ける番号

	string_t line;						///< 最後に言った言葉（"found" など）
	float talk_timer = 6.f;				///< 次の独り言までの時間の割合（0 で言う。間の長さは状態で変わる）
	int   talk_count = 0;
	bool  is_humming = false;			///< 体の動力のうなりを鳴らしているか

	string_t get_sound_name( const string_t& name ) const { return name + "-" + std::to_string( index ); }
};

} // namespace blue_sky::ecs
