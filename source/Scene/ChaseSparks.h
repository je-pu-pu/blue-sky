#pragma once

#include <blue_sky/effect/ParticleEffect.h>

/// ネズミ花火の火花（追いかけっこ）の設定。走り回る花火に ThrownItemSystem がついて回らせる
namespace blue_sky::chase_sparks
{

constexpr float run_time = 3.f;    ///< 走り回って鳴る時間 (s)。音（chase-rat-firework.ogg）の「パン！」に合わせる

inline effect::ParticleEffectSetting make_base()
{
	effect::ParticleEffectSetting s;
	s.texture = "media/texture/chase/spark.png";
	s.columns = s.rows = 2;
	s.sun_color   = core::Color( 1.75f, 0.92f, 0.22f, 1.f );
	s.shade_color = core::Color( 0.45f, 0.18f, 0.05f, 1.f );
	s.softness  = 0.04f;
	s.near_fade = 0.25f;
	s.is_blocked = s.is_shaded = false;    // それ自体が光る
	return s;
}

/// 走る間、まき散らす火花
inline const effect::ParticleEffectSetting& get_trail_setting()
{
	static const effect::ParticleEffectSetting setting = []
	{
		auto s = make_base();
		effect::ParticleLayer spray;
		spray.count       = 620;
		spray.radius      = { 0.35f, 1.5f };
		spray.height      = { 0.05f, 0.85f };
		spray.birth       = { 0.f, run_time - 0.1f };
		spray.life        = { 0.10f, 0.30f };
		spray.fade_in     = 0.01f;
		spray.fade_out    = 0.16f;
		spray.burst_speed = 9.f;
		spray.gravity     = 4.f;
		spray.size        = { 0.08f, 0.22f };
		spray.start_scale = 0.7f;
		spray.alpha       = 1.f;
		spray.angle       = 3.14f;
		spray.spin        = 5.f;

		// 本体のまわりの、明るい芯
		auto core = spray;
		core.count  = 120;
		core.radius = { 0.f, 0.12f };
		core.size   = { 0.26f, 0.44f };
		core.life   = { 0.04f, 0.10f };
		core.gravity = 0.f;
		s.layers = { spray, core };
		return s;
	}();
	return setting;
}

/// 最後の「パン！」
inline const effect::ParticleEffectSetting& get_burst_setting()
{
	static const effect::ParticleEffectSetting setting = []
	{
		auto s = make_base();
		effect::ParticleLayer burst;
		burst.count       = 170;
		burst.radius      = { 0.5f, 2.2f };
		burst.height      = { -0.1f, 1.f };
		burst.birth       = { 0.f, 0.03f };
		burst.life        = { 0.12f, 0.40f };
		burst.fade_in     = 0.01f;
		burst.fade_out    = 0.30f;
		burst.burst_speed = 8.f;
		burst.gravity     = 5.f;
		burst.size        = { 0.12f, 0.34f };
		burst.start_scale = 0.8f;
		burst.alpha       = 1.f;
		burst.angle       = 3.14f;
		burst.spin        = 4.f;

		auto flash = burst;
		flash.count  = 5;
		flash.radius = { 0.f, 0.2f };
		flash.size   = { 0.9f, 1.4f };
		flash.life   = { 0.03f, 0.08f };
		flash.fade_out = 0.12f;
		flash.gravity = 0.f;
		s.layers = { burst, flash };
		return s;
	}();
	return setting;
}

} // namespace blue_sky::chase_sparks
