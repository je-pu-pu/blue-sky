#include "ToolSystem.h"

#include <Scene/ChaseSmoke.h>
#include <blue_sky/ecs/SoundRequest.h>
#include <blue_sky/ecs/component/ParticleEffectComponent.h>

#include <core/TimeManager.h>
#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <cmath>

namespace blue_sky::ecs
{

using core::math::Vector;

void ToolSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;

	select( game );
	throw_item( game );
	update_firework( game );
	update_smoke( game );
	update_umbrella( game );

	if ( player.tool.switch_timer > 0.f ) { player.tool.switch_timer -= time_manager_->get_delta_time(); }
}

void ToolSystem::select( chase::Game& game ) const
{
	auto& player = game.player;

	constexpr int count = static_cast< int >( ChaseItem::Max );
	int index = static_cast< int >( player.tool.selected );
	if ( player.input.wheel != 0 && ! player.tool.is_looking )  { index = ( index + ( player.input.wheel > 0 ? count - 1 : 1 ) ) % count; }
	if ( player.input.number >= 0 ) { index = player.input.number; }

	if ( index != static_cast< int >( player.tool.selected ) )
	{
		player.tool.selected = static_cast< ChaseItem >( index );
		sound_request::play( player.entity, "select" );
		player.tool.switch_timer = 0.15f;
	}
}

void ToolSystem::throw_item( chase::Game& game ) const
{
	auto& player = game.player;

	constexpr float throw_time = 0.35f;
	const float dt = time_manager_->get_delta_time();
	player.tool.landed_item = ChaseItem::None;

	const bool can_throw = ( player.tool.selected == ChaseItem::Firework && player.tool.firework_count > 0 ) || player.tool.selected == ChaseItem::Smoke;
	if ( player.tool.throw_timer <= 0.f && player.input.use && can_throw && player.hiding.phase == HidingComponent::Phase::None )
	{
		const Vector forward( std::sin( player.fps.yaw ), 0.f, std::cos( player.fps.yaw ) );
		const Vector right( forward.z(), 0.f, -forward.x() );
		const Vector eye = player.get_eye() - Vector( 0.f, 0.1f, 0.f );    // 覗いていれば、角の向こうへ投げられる

		// 壁の手前で止める（最も遠くて 8m）
		float reach = 8.f;
		while ( reach > 1.f && physics_manager_->ray_test( eye + forward * 0.5f, eye + forward * ( reach + 0.4f ) ) ) { reach -= 0.5f; }

		player.tool.throw_item = player.tool.selected;
		if ( player.tool.throw_item == ChaseItem::Firework ) { --player.tool.firework_count; }
		player.tool.throw_from = eye + right * ( 0.3f * ( 1.f - std::abs( player.posture.lean ) ) ) + forward * 0.5f - Vector( 0.f, 0.3f, 0.f );
		player.tool.throw_to   = Vector( eye.x() + forward.x() * reach, 0.2f, eye.z() + forward.z() * reach );
		if ( player.tool.throw_item == ChaseItem::Smoke )    // 煙は、落ちた面（屋根・段の上も）から上がる
		{
			player.tool.throw_to.set_y( chase::find_floor( * physics_manager_, player, Vector( player.tool.throw_to.x(), eye.y(), player.tool.throw_to.z() ), 30.f ).value_or( 0.f ) + 0.2f );
		}
		player.tool.throw_timer = throw_time;
		sound_request::play( player.entity, "throw" );
	}

	if ( player.tool.throw_timer <= 0.f ) { return; }

	player.tool.throw_timer -= dt;
	auto* thrown = chase::find_transform( game, player.tool.thrown_id );
	if ( player.tool.throw_timer <= 0.f )
	{
		player.tool.landed_item = player.tool.throw_item;
		thrown->transform.set_position( Vector( 0.f, -1000.f, 0.f ) );
		return;
	}

	const float t = 1.f - player.tool.throw_timer / throw_time;
	thrown->transform.set_position( player.tool.throw_from + ( player.tool.throw_to - player.tool.throw_from ) * t + Vector( 0.f, 4.f * t * ( 1.f - t ), 0.f ) );
}

void ToolSystem::update_firework( chase::Game& game ) const
{
	auto& stage = game.stage;
	auto& player = game.player;

	auto* firework = game.entity_manager.find( stage.firework_id );
	auto* t  = firework->get_component< core::ecs::TransformComponent >();
	auto* pv = firework->get_component< PerceivableComponent >();

	// 落ちた所で鳴らす
	if ( player.tool.landed_item == ChaseItem::Firework )
	{
		const Vector land( player.tool.throw_to.x(), 0.2f, player.tool.throw_to.z() );
		t->transform.set_position( land );
		pv->emitting_noise = true;
		player.tool.firework_timer    = 3.0f;
		sound_request::play_at( player.entity, "firework", land );   // 花火（陽動・投擲地点で鳴る）
	}

	// 発音タイマ。尽きたら無音にして地下へ退避（視界にも入らないように）。
	if ( player.tool.firework_timer > 0.f )
	{
		player.tool.firework_timer -= time_manager_->get_delta_time();
		if ( player.tool.firework_timer <= 0.f )
		{
			pv->emitting_noise = false;
			t->transform.set_position( Vector( 0.f, -1000.f, 0.f ) );
		}
	}
}

void ToolSystem::update_smoke( chase::Game& game ) const
{
	auto& stage = game.stage;
	auto& player = game.player;

	auto* t = chase::find_transform( game, stage.smoke_id );

	// 落ちた所から煙が上がる
	if ( player.tool.landed_item == ChaseItem::Smoke )
	{
		const Vector land( player.tool.throw_to.x(), player.tool.throw_to.y() - 0.2f + chase_smoke::height, player.tool.throw_to.z() );
		t->transform.set_position( land );
		player.tool.smoke_timer = 5.0f;

		// 遮る球は 1 つだけなので、前の煙は薄れさせる
		auto* last = player.tool.smoke_effect ? game.entity_manager.find( * player.tool.smoke_effect ) : nullptr;
		if ( last ) { last->get_component< ParticleEffectComponent >()->fade_time = 0.6f; }

		auto* smoke = game.entity_manager.create_entity();
		auto* smoke_transform = smoke->add_component< core::ecs::TransformComponent >();
		smoke_transform->transform.set_identity();
		smoke_transform->transform.set_position( land );
		auto* effect = smoke->add_component< ParticleEffectComponent >();
		effect->setting = & chase_smoke::get_setting();
		effect->ignored_entity = static_cast< core::ecs::EntityId >( player.entity->get_id() );
		player.tool.smoke_effect = static_cast< core::ecs::EntityId >( smoke->get_id() );

		sound_request::play_at( player.entity, "smoke", land );   // 煙玉（投擲地点で鳴る）
	}

	// 有効タイマ。尽きたら地下へ退避（視線を遮らないように）。
	if ( player.tool.smoke_timer > 0.f )
	{
		player.tool.smoke_timer -= time_manager_->get_delta_time();
		if ( player.tool.smoke_timer <= 0.f )
		{
			t->transform.set_position( Vector( 0.f, -1000.f, 0.f ) );
		}
	}
}

void ToolSystem::update_umbrella( chase::Game& game ) const
{
	auto& player = game.player;

	// 接地したら閉じる（次の落下ではまた 1 個必要）。
	// is_grounded は System が出すので 1 フレーム前の値だが、開閉の判断には十分。
	if ( player.fps.is_grounded )
	{
		player.fps.umbrella_open = false;
		return;
	}

	// 空中で左ボタンを押している間だけ開く。閉→開になる瞬間に 1 個消費する。
	// press で見るのは、地上で構えたまま縁から踏み出す（＝空中に出た瞬間に開く）ため。
	if ( player.input.use_held && player.tool.selected == ChaseItem::Umbrella )
	{
		if ( ! player.fps.umbrella_open && player.tool.umbrella_count > 0 )
		{
			--player.tool.umbrella_count;
			player.fps.umbrella_open = true;
			sound_request::play( player.entity, "umbrella" );   // 傘を開く
		}
	}
	else
	{
		player.fps.umbrella_open = false;
	}
}

} // namespace blue_sky::ecs
