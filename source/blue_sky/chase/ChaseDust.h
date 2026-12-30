#pragma once

#include <blue_sky/effect/ParticleEffect.h>

/// 石が壁や地面に当たったときの、小さな土ぼこり（追いかけっこ）。ThrownItemSystem が出す
namespace blue_sky::chase_dust
{

inline const effect::ParticleEffectSetting& get_setting()
{
	static const effect::ParticleEffectSetting setting = []
	{
		effect::ParticleEffectSetting s;
		s.texture = "media/texture/chase/smoke.png";
		s.columns = s.rows = 2;
		s.is_blocked = false;

		effect::ParticleLayer puff;
		puff.count       = 14;
		puff.radius      = { 0.05f, 0.32f };
		puff.height      = { -0.05f, 0.25f };
		puff.birth       = { 0.f, 0.05f };
		puff.life        = { 0.30f, 0.65f };
		puff.fade_in     = 0.02f;
		puff.fade_out    = 0.35f;
		puff.burst_speed = 6.f;
		puff.size        = { 0.14f, 0.34f };
		puff.start_scale = 0.4f;
		puff.alpha       = 0.55f;
		s.layers = { puff };
		return s;
	}();
	return setting;
}

} // namespace blue_sky::chase_dust
