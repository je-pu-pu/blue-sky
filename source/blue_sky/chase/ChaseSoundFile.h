#pragma once

#include <core/sound/DistanceModel.h>

#include <map>
#include <string>
#include <vector>

/**
 * 追いかけっこの音の届き方の表（media/chase/sound.toml）
 *
 * 種類ごとに「どこまで元の大きさか・どこで消えるか・離れるとどれだけこもるか」を書く。ビルドせずに直せる。
 * どの音がどの種類かは ChaseScene::load_sounds で決める。プレイヤーに聞こえる音だけの話で、敵が音に気づく距離には関わらない
 */
namespace blue_sky::chase_stage
{

/// 音の種類（sound.toml の表の名前）
constexpr const char* SOUND_KINDS[] = { "talk", "shout", "gun", "aim", "alarm", "chase", "step", "hum", "bang", "object" };

struct SoundFile
{
	std::map< std::string, core::sound::DistanceModel > kinds;

	/// 読めなかった所（"ファイル:行: 理由"）。その種類は、既定の届き方で鳴る
	std::vector< std::string > warnings;

	/// 種類の届き方（表に無ければ既定）
	core::sound::DistanceModel get( const std::string& kind ) const;
};

constexpr const char* SOUND_FILE = "media/chase/sound.toml";

SoundFile parse_sound_file( const std::string& text, const std::string& file_name );

/// ファイルから読む。開けなければ warnings に残し、全部が既定になる
SoundFile load_sound_file( const std::string& file_name );

} // namespace blue_sky::chase_stage
