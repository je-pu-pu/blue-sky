#include "RobotLightSystem.h"

#include <blue_sky/chase/ChaseBurst.h>
#include <blue_sky/chase/ChaseSmoke.h>
#include <blue_sky/ConstantBuffers.h>
#include <blue_sky/ecs/chase/RobotLook.h>
#include <blue_sky/ecs/component/ParticleEffectComponent.h>
#include <blue_sky/graphics/GraphicsManager.h>

#include <core/ecs/Entity.h>
#include <core/ecs/EntityManager.h>
#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>
#include <imgui.h>

namespace blue_sky::ecs
{

using core::math::Vector;

void RobotLightSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& enemies = game.enemies;

	for ( auto& enemy : enemies )
	{
		draw_lamps( game, enemy );
		draw_gun( game, enemy );
	}
}

void RobotLightSystem::draw_lamps( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& player = game.player;

	// 灯のまわりの光のにじみ。目から見えている灯だけに付ける（壁の向こうの敵は分からない）
	const auto&  frame = graphics_manager_->get_frame_render_data()->data();
	const ImVec2 size  = ImGui::GetIO().DisplaySize;
	const float  unit  = size.y / 1080.f;
	const Vector eye   = player.get_eye();
	const Vector forward = enemy.transform.transform.forward();
	const Vector color = robot::get_lamp_color( enemy.alert.state, enemy.pursuit.is_wary() );
	auto* draw = ImGui::GetBackgroundDrawList();
	auto* smoke_entity = player.tool.smoke_effect ? game.entity_manager.find( * player.tool.smoke_effect ) : nullptr;
	const auto* smoke  = smoke_entity ? smoke_entity->get_component< ParticleEffectComponent >() : nullptr;

	for ( std::size_t i = 0; i < 3; ++i )
	{
		const Vector to_eye = eye - enemy.body.lamp_position[ i ];
		const float  distance = to_eye.length();
		if ( enemy.body.lamp_power[ i ] <= 0.f || distance < 0.3f ) { continue; }

		// 目と胸の灯は、前からだけ見える
		const float yaw = std::atan2( forward.x(), forward.z() ) + ( i == 0 ? enemy.body.head_yaw : 0.f );
		const float facing = i == 1 ? 1.f : std::clamp( ( std::sin( yaw ) * to_eye.x() + std::cos( yaw ) * to_eye.z() ) / distance * 2.f, 0.f, 1.f );
		if ( facing <= 0.f || physics_manager_->ray_test( enemy.body.lamp_position[ i ], eye - to_eye * ( 0.5f / distance ) ) ) { continue; }

		const Vector clip = ( Vector( enemy.body.lamp_position[ i ].x(), enemy.body.lamp_position[ i ].y(), enemy.body.lamp_position[ i ].z(), 1.f ) * frame.view ) * frame.projection;
		if ( clip.w() < 0.25f ) { continue; }
		const float clearness = smoke ? chase_smoke::get_clearness( eye, enemy.body.lamp_position[ i ], smoke_entity->get_component< core::ecs::TransformComponent >()->transform.get_position(), smoke->age ) : 1.f;    // 煙越しの光は弱まる
		if ( clearness < 0.05f ) { continue; }

		const ImVec2 at( ( clip.x() / clip.w() * 0.5f + 0.5f ) * size.x, ( 0.5f - clip.y() / clip.w() * 0.5f ) * size.y );
		const float radius = std::clamp( ( i == 1 ? 250.f : 170.f ) / clip.w(), 14.f, 95.f ) * unit * ( 0.6f + 0.4f * enemy.body.lamp_power[ i ] );
		constexpr int layers = 14;    // 薄い円を重ねて、中心ほど明るく、縁の線が見えないようにする
		for ( int k = 0; k < layers; ++k )
		{
			const float r = 1.f - static_cast< float >( k ) / layers;
			draw->AddCircleFilled( at, radius * r, IM_COL32( static_cast< int >( color.x() * 255.f ), static_cast< int >( color.y() * 255.f ), static_cast< int >( color.z() * 255.f ), static_cast< int >( ( std::min )( 1.f, enemy.body.lamp_power[ i ] ) * facing * clearness * ( 2.f + 9.f * ( 1.f - r ) ) + 0.5f ) ), 40 );
		}
	}
}

void RobotLightSystem::draw_gun( chase::Game& game, chase::Enemy& enemy ) const
{
	auto& player = game.player;

	if ( enemy.gun.bullet_timer <= 0.f && ( ! enemy.gun.is_aiming || enemy.gun.burst_left > 0 ) ) { return; }

	const auto&  frame = graphics_manager_->get_frame_render_data()->data();
	const ImVec2 size  = ImGui::GetIO().DisplaySize;
	auto clip = [&] ( const Vector& p ) { return ( Vector( p.x(), p.y(), p.z(), 1.f ) * frame.view ) * frame.projection; };

	const float unit = size.y / 1080.f;
	auto* draw = ImGui::GetForegroundDrawList();

	// 画面に重ねて描くので、屋根や壁の向こうの光と弾の筋は、自分で隠す
	const Vector camera = player.get_eye();
	auto is_shown = [&] ( const Vector& p )
	{
		const auto wall = physics_manager_->ray_test_closest( camera, p, & player.body.handle );
		return ! wall.hit || ( wall.point - p ).length() < 0.15f;
	};
	const bool is_muzzle_shown = is_shown( enemy.gun.bullet_timer > 0.f ? enemy.gun.bullet_from : enemy.gun.muzzle );
	if ( enemy.gun.bullet_timer <= 0.f && ! is_muzzle_shown ) { return; }

	// 狙っている間 : 銃の照準の光。腕が上がるにつれて強くなり、向ききると鋭く光る（この後すぐ撃たれる）
	if ( enemy.gun.is_aiming && enemy.gun.bullet_timer <= 0.f )
	{
		const Vector eye = clip( enemy.gun.muzzle );
		if ( eye.w() < 0.25f ) { return; }
		const ImVec2 at( ( eye.x() / eye.w() * 0.5f + 0.5f ) * size.x, ( 0.5f - eye.y() / eye.w() * 0.5f ) * size.y );
		const bool  is_locked = enemy.gun.aim_timer >= chase_burst::arm_time;
		const float power = enemy.body.arm * enemy.body.arm;
		const float radius = ( is_locked ? 34.f : 16.f ) * unit * power;
		for ( const float r : { 1.f, 0.6f, 0.32f } ) { draw->AddCircleFilled( at, radius * r, IM_COL32( 255, 50, 30, static_cast< int >( 70 * power ) ) ); }
		draw->AddCircleFilled( at, 3.5f * unit * power, IM_COL32( 255, 235, 225, 255 ) );
		if ( is_locked )
		{
			draw->AddLine( ImVec2( at.x - radius * 2.6f, at.y ), ImVec2( at.x + radius * 2.6f, at.y ), IM_COL32( 255, 120, 90, 200 ), 2.f * unit );
			draw->AddLine( ImVec2( at.x, at.y - radius * 1.3f ), ImVec2( at.x, at.y + radius * 1.3f ), IM_COL32( 255, 120, 90, 160 ), 2.f * unit );
		}
		return;
	}

	// 弾の筋。目の後ろへ抜ける所と、陰になっている所は描かない
	constexpr float near_w = 0.25f;
	const float fade = ( std::min )( 1.f, enemy.gun.bullet_timer / 0.06f );
	auto to_screen = [&] ( const Vector& p ) { return ImVec2( ( p.x() / p.w() * 0.5f + 0.5f ) * size.x, ( 0.5f - p.y() / p.w() * 0.5f ) * size.y ); };
	auto cut = [&] ( const Vector& in, const Vector& out ) { const float t = ( near_w - in.w() ) / ( out.w() - in.w() ); return Vector( in.x() + ( out.x() - in.x() ) * t, in.y() + ( out.y() - in.y() ) * t, 0.f, near_w ); };
	constexpr int pieces = 12;
	for ( int i = 0; i < pieces; ++i )
	{
		const Vector path = enemy.gun.bullet_to - enemy.gun.bullet_from, from = enemy.gun.bullet_from + path * ( static_cast< float >( i ) / pieces ), to = enemy.gun.bullet_from + path * ( static_cast< float >( i + 1 ) / pieces );
		Vector a = clip( from ), b = clip( to );
		if ( ( a.w() < near_w && b.w() < near_w ) || ! is_shown( ( from + to ) * 0.5f ) ) { continue; }
		if ( a.w() < near_w ) { a = cut( b, a ); }
		if ( b.w() < near_w ) { b = cut( a, b ); }
		draw->AddLine( to_screen( a ), to_screen( b ), IM_COL32( 255, 190, 90, static_cast< int >( 70 * fade ) ), 14.f * unit );
		draw->AddLine( to_screen( a ), to_screen( b ), IM_COL32( 255, 244, 210, static_cast< int >( 235 * fade ) ), 3.f * unit );
	}

	// 壁や地面に当たった火花
	if ( const Vector spark = clip( enemy.gun.bullet_to ); enemy.gun.is_wall_hit && spark.w() > near_w && is_shown( enemy.gun.bullet_to ) )
	{
		const ImVec2 at = to_screen( spark );
		const float radius = ( std::min )( 160.f / spark.w(), 90.f ) * unit;
		for ( int i = 0; i < 6; ++i )
		{
			const float a = 1.047f * i + 0.7f * enemy.gun.burst_left, length = radius * ( i % 2 ? 1.f : 0.6f );
			draw->AddLine( at, ImVec2( at.x + std::cos( a ) * length, at.y + std::sin( a ) * length ), IM_COL32( 255, 210, 120, static_cast< int >( 230 * fade ) ), 2.5f * unit );
		}
		draw->AddCircleFilled( at, radius * 0.25f, IM_COL32( 255, 245, 210, static_cast< int >( 240 * fade ) ) );
	}
	if ( ! is_muzzle_shown ) { return; }

	// 銃口の火 : 長さの違う光の筋を放射状に。近いほど大きい
	const Vector muzzle = clip( enemy.gun.bullet_from );
	if ( muzzle.w() < near_w ) { return; }
	const ImVec2 at = to_screen( muzzle );
	const float  radius = ( std::min )( 420.f / muzzle.w(), 260.f ) * unit * ( 0.6f + 0.4f * fade );
	for ( const float r : { 1.f, 0.6f, 0.3f } ) { draw->AddCircleFilled( at, radius * 0.8f * r, IM_COL32( 255, 170, 60, static_cast< int >( 60 * fade ) ) ); }
	for ( int i = 0; i < 9; ++i )
	{
		const float a = 0.35f + i * 0.698f + 0.4f * enemy.gun.burst_left, length = radius * ( i % 3 == 0 ? 1.4f : i % 3 == 1 ? 0.8f : 1.05f ), width = radius * 0.13f;
		draw->AddTriangleFilled( ImVec2( at.x - std::sin( a ) * width, at.y + std::cos( a ) * width ), ImVec2( at.x + std::sin( a ) * width, at.y - std::cos( a ) * width ),
			ImVec2( at.x + std::cos( a ) * length, at.y + std::sin( a ) * length ), IM_COL32( 255, 215, 120, static_cast< int >( 230 * fade ) ) );
	}
	draw->AddCircleFilled( at, radius * 0.28f, IM_COL32( 255, 250, 230, static_cast< int >( 255 * fade ) ) );
}

} // namespace blue_sky::ecs
