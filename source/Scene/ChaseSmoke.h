#pragma once

#include <blue_sky/effect/ParticleEffect.h>

/**
 * 煙玉の煙（追いかけっこ）の設定
 *
 * 出す・進める・描くのは ParticleEffectSystem。
 * 敵の視線を遮る判定（半径 3.5m の球・5 秒）は EnemyAiTestScene と SmokeComponent が持つ。見た目はそれに合わせてある。
 */
namespace blue_sky::chase_smoke
{

using core::math::Vector;

constexpr float radius = 3.5f;    ///< 遮る球の半径 (m)
constexpr float height = 1.2f;    ///< 煙の中心の、落ちた面からの高さ (m)
constexpr effect::Range life = { 4.2f, 5.f };    ///< 薄れはじめるまで (s)。遮るのは 5 秒なので、その少し前から

inline const effect::ParticleEffectSetting& get_setting()
{
	static const effect::ParticleEffectSetting setting = []
	{
		effect::ParticleEffectSetting s;
		s.texture = "media/texture/chase/smoke.png";
		s.columns = s.rows = 2;
		s.origin  = Vector( 0.f, -height + 0.3f, 0.f );    // 玉が落ちた所
		s.wind    = Vector( 0.10f, 0.f, 0.05f );
		s.sway    = 0.10f;

		// 全体を埋める。地面の下には出さない
		effect::ParticleLayer body;
		body.count     = 58;
		body.radius    = { 0.55f, 2.45f };
		body.height    = { -0.35f, 1.f };
		body.size      = { 1.35f, 1.95f };
		body.birth     = { 0.f, 0.12f };
		body.life      = life;
		body.fade_out  = 1.1f;
		body.rise      = 0.07f;
		body.fade_rise = 0.5f;

		// 立った人の胸から頭の高さで、外側を囲む
		effect::ParticleLayer side = body;
		side.count  = 10;
		side.shape  = effect::ParticleShape::Ring;
		side.radius = { 2.2f, 2.6f };
		side.height = { 0.f, 0.5f };
		side.size   = { 1.5f, 1.8f };

		// 地面を這って広がる
		effect::ParticleLayer skirt = side;
		skirt.radius = { 2.4f, 3.3f };
		skirt.height = { -0.75f, -0.45f };
		skirt.size   = { 1.1f, 1.45f };
		skirt.rise   = skirt.fade_rise = 0.f;

		// 玉から出続けて、立ちのぼる
		effect::ParticleLayer plume = body;
		plume.count       = 18;
		plume.shape       = effect::ParticleShape::Ring;
		plume.radius      = { 0.2f, 1.3f };
		plume.height      = { 1.6f, 2.7f };
		plume.size        = { 1.1f, 1.6f };
		plume.birth       = { 0.15f, 3.55f };
		plume.life        = { 1.1f, 1.1f };
		plume.fade_in     = 0.5f;
		plume.burst_speed = 0.f;
		plume.open_time   = 2.2f;

		s.layers = { body, side, skirt, plume };
		return s;
	}();
	return setting;
}

/// a から b がどれだけ見通せるか（1 : 煙が無い　0 : 見えない）。物の光を煙越しに弱めるのに使う
inline float get_clearness( const Vector& a, const Vector& b, const Vector& center, float age )
{
	const Vector d = b - a;
	const float length = d.length();
	const float duration = effect::get_duration( get_setting() );
	if ( length < 0.001f || age < 0.f || age >= duration ) { return 1.f; }

	const Vector n = d * ( 1.f / length );
	const Vector to = center - a;
	const float along = to.x() * n.x() + to.y() * n.y() + to.z() * n.z();
	const float side2 = to.x() * to.x() + to.y() * to.y() + to.z() * to.z() - along * along;
	const float r = radius * ( 1.f - std::exp( -6.f * age ) );
	if ( side2 >= r * r ) { return 1.f; }

	const float half   = std::sqrt( r * r - side2 );
	const float inside = ( std::max )( 0.f, ( std::min )( length, along + half ) - ( std::max )( 0.f, along - half ) );
	return std::exp( -inside * 1.6f * ( 1.f - effect::smooth( ( age - life.low ) / ( duration - life.low ) ) ) );
}

} // namespace blue_sky::chase_smoke
