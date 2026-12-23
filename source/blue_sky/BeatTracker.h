#pragma once

#include <algorithm>
#include <cmath>

namespace blue_sky
{

/**
 * 曲の音の強さから拍を見つけ、拍の進み具合（BeatProgress : 拍の頭で 1、次の拍へ向けて 0）を出す
 *
 * BGM は音のファイルで、拍の位置を持たない。そこで、音の強さが直前 1 秒ほどの平均を大きく上回り始めた瞬間を拍とする。
 * 強さそのものは曲ごとに大きく違うので、平均との比で見る。続けて鳴る音を全部拾わないよう、拍の後しばらくは次を数えない。
 * 次の拍がいつ来るかは、これまでの拍の間隔の平均から推す
 */
class BeatTracker
{
public:
	static constexpr float THRESHOLD = 0.35f;		///< 平均をこれだけ上回り始めたら拍（平均との比）
	static constexpr float MIN_INTERVAL = 0.18f;	///< 拍の後、次の拍を数えない秒数
	static constexpr float MAX_INTERVAL = 1.5f;		///< これより間が空いたら、拍の間隔の平均に入れない
	static constexpr float START_INTERVAL = 0.5f;	///< 拍の間隔の、最初の見込み（BPM 120）

private:
	float average_ = 0.f;
	float last_pulse_ = 0.f;
	float since_beat_ = 1000.f;
	float interval_ = START_INTERVAL;
	int count_ = 0;

public:
	/**
	 * 1 フレーム進める
	 *
	 * @param level 今の音の強さ（0 以上。0 なら曲が無い・反応しない）
	 * @param elapsed 前のフレームからの秒数
	 * @return このフレームで拍が来たか
	 */
	bool update( float level, float elapsed )
	{
		const float dt = std::clamp( elapsed, 0.f, 0.1f );

		level = std::max( level, 0.f );
		average_ += ( level - average_ ) * ( 1.f - std::exp( -dt / 1.f ) );
		since_beat_ += dt;

		const float pulse = level > 0.f ? ( level - average_ ) / std::max( average_, 0.01f ) : 0.f;
		const bool is_beat = pulse > THRESHOLD && last_pulse_ <= THRESHOLD && since_beat_ > MIN_INTERVAL;

		last_pulse_ = pulse;

		if ( is_beat )
		{
			if ( since_beat_ < MAX_INTERVAL )
			{
				interval_ += ( since_beat_ - interval_ ) * 0.3f;
			}

			since_beat_ = 0.f;
			++count_;
		}

		return is_beat;
	}

	/// 拍の進み具合（拍の頭で 1、次の拍の見込みの時刻で 0。拍がまだ無ければ 0）
	float get_progress() const { return count_ > 0 ? std::clamp( 1.f - since_beat_ / interval_, 0.f, 1.f ) : 0.f; }

	/// これまでに来た拍の数
	int get_count() const { return count_; }

	/// 拍の間隔の見込み（秒）
	float get_interval() const { return interval_; }
};

} // namespace blue_sky
