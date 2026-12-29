#include "PlayerBehaviorSystem.h"

#include <GameObject/GameObjectContext.h>
#include <blue_sky/graphics/ResourceResolver.h>
#include <blue_sky/graphics/Model.h>
#include <blue_sky/graphics/Line.h>

#include <blue_sky/ecs/CollisionQuery.h>
#include <blue_sky/ecs/PlayerObject.h>
#include <blue_sky/ecs/component/FlickerComponent.h>
#include <blue_sky/ecs/component/ObjectRenderComponent.h>
#include <blue_sky/ecs/component/SimpleObjectComponent.h>

#include <core/ecs/EntityManager.h>

#include <common/math.h>

#include <core/physics/PhysicsManager.h>

#include <algorithm>
#include <cmath>

namespace blue_sky::ecs
{

namespace
{

using core::Vector;

/// 足場のレイが当たる物か（以前の ClosestNotMe と同じ決まり。自分は ray_test_closest が除く）
core::physics::BodyFilter make_ray_filter( const core::ecs::EntityManager* entity_manager, bool include_soft_footing )
{
	return [ entity_manager, include_soft_footing ] ( std::optional< core::ecs::EntityId > tag )
	{
		return collision::is_ray_target( entity_manager, tag, include_soft_footing );
	};
}

} // namespace

PlayerBehaviorSystem::PlayerBehaviorSystem( const GameObjectContext* context, const graphics::ResourceResolver* resources )
	: context_( context )
	, resources_( resources )
{

}

void PlayerBehaviorSystem::update()
{
	id_list_.clear();

	for ( const auto& i : get_component_list() )
	{
		id_list_.push_back( i.first );
	}

	std::sort( id_list_.begin(), id_list_.end() );

	for ( const core::ecs::EntityId id : id_list_ )
	{
		update_player( PlayerObject( get_entity_manager()->find( id ) ) );
	}
}

void PlayerBehaviorSystem::update_player( PlayerObject self )
{
	if ( ! self.is_valid() || ! self.body )
	{
		return;
	}

	const float_t delta_time = context_->get_delta_time();

	PlayerBehaviorComponent& p = * self.behavior;

	self.body->set_activation_state_active();

	update_on_footing( self );
	update_jumpable( self );
	update_jumping( self );
	update_located_to_die( self );
	update_facing_to_block( self );
	update_can_clamber( self );
	update_can_peer_down( self );
	update_can_throw( self );

	p.action_timer += delta_time;

	if ( p.action_mode == ActionMode::BALLOON )
	{
		const Vector v = self.velocity();
		self.object.set_velocity( Vector( v.x(), std::min( PlayerBehaviorComponent::BalloonMaxVelocity, math::chase( v.y(), PlayerBehaviorComponent::BalloonMaxVelocity, v.y() < 0.f ? PlayerBehaviorComponent::BalloonChaseSpeedDown : PlayerBehaviorComponent::BalloonChaseSpeedUp ) ), v.z() ) );

		if ( self.location().y() - p.action_base_position.y() >= PlayerBehaviorComponent::BalloonActionLength )
		{
			self.play_sound( "balloon-burst" );
			self.set_action_mode( ActionMode::NONE );
			p.is_jumping = true;
			p.is_action_pre_finish = false;
		}
		else if ( self.location().y() - p.action_base_position.y() >= PlayerBehaviorComponent::BalloonActionLength * PlayerBehaviorComponent::BalloonPreFinishRatio )
		{
			p.is_action_pre_finish = true;
		}
	}
	else if ( p.action_mode == ActionMode::ROCKET )
	{
		// ロケット
		if ( ( self.location() - p.action_base_position ).length() >= PlayerBehaviorComponent::RocketActionLength || p.action_timer >= PlayerBehaviorComponent::RocketTimeout )
		{
			self.finish_rocketing();
		}
		else if ( ( self.location() - p.action_base_position ).length() >= PlayerBehaviorComponent::RocketActionLength * PlayerBehaviorComponent::RocketPreFinishRatio )
		{
			p.is_action_pre_finish = true;
		}
	}

	if ( p.is_flickering )
	{
		const auto* flicker = self.entity->get_component< FlickerComponent >();
		self.object.update_velocity_by_flicker( Vector( self.location().x(), p.action_base_position.y(), self.location().z() ), flicker ? flicker->scale : 1.f, context_->get_scene_elapsed_time() );
	}

	if ( ! p.can_peer_down )
	{
		p.eye_depth *= PlayerBehaviorComponent::EyeDepthDecay;
		p.eye_depth = math::clamp( p.eye_depth, 0.f, 1.f );
	}

	// 線の色（モデルはプレイヤーだけのもの。描画が無ければ変えない）
	const auto* render = self.entity->get_component< ObjectRenderComponent >();
	graphics::Model* model = render && resources_ ? resources_->resolve_model( render->model ) : nullptr;
	graphics::Line* line = model ? model->get_line() : nullptr;

	if ( p.is_located_on_safe )
	{
		if ( line ) { line->set_color( core::Color( 0.25f, 0.25f, 1.f, 0.f ) ); }
	}
	else if ( p.is_located_on_die )
	{
		if ( line ) { line->set_color( core::Color( 1.f, 0.f, 0.f, 0.f ) ); }

		if ( ! self.object.is_dead() && ! p.is_on_footing && ! p.is_on_ladder && self.body->get_linear_velocity().y() < PlayerBehaviorComponent::FallSoundVelocity && self.location().y() > 10.f && self.location().y() < 30.f && p.action_mode == ActionMode::NONE )
		{
			self.play_sound( "fall", false, false );
		}
	}
	else
	{
		if ( line ) { line->set_color( core::Color( 0.f, 0.f, 0.f, -0.25f ) ); }
	}

	if ( p.is_on_footing )
	{
		if ( p.is_located_on_die )
		{
			self.kill();
		}
		else
		{
			// 通常着地
			if ( self.velocity().y() < -PlayerBehaviorComponent::LandingVelocityThreshold )
			{
				self.stop_sound( "fall" );
				self.play_sound( "land", false, false );

				// バウンドしないようにする
				const Vector v = self.velocity();
				self.object.set_velocity( Vector( v.x(), 0.f, v.z() ) );
			}

			p.last_footing_height = self.location().y();
		}

		if ( p.action_mode != ActionMode::BALLOON )
		{
			p.balloon_sequence_count = 0;
		}
	}

	if ( ! p.is_located_on_die || p.is_on_ladder )
	{
		self.stop_sound( "fall" );
	}

	if ( self.object.is_dead() )
	{
		p.eye_height *= PlayerBehaviorComponent::DeadEyeDecay;
		p.eye_height = std::max( p.eye_height, PlayerBehaviorComponent::DeadEyeMinHeight );
	}

	p.uncontrollable_timer = math::chase< float_t >( p.uncontrollable_timer, 0.f, delta_time );

	limit_velocity( self );

	update_gravity( self );

	// 当たり判定のためにリセット
	p.is_on_ladder = false;
}

void PlayerBehaviorSystem::limit_velocity( PlayerObject& self )
{
	const PlayerBehaviorComponent& p = * self.behavior;

	// 横（x・z）の速さを ±20 に収める（以前の ActiveObject::limit_velocity）
	auto limit_max_speed = [ & ]
	{
		Vector v( self.body->get_linear_velocity() );

		v.set_x( math::clamp( v.x(), -PlayerBehaviorComponent::MaxSpeed, PlayerBehaviorComponent::MaxSpeed ) );
		v.set_z( math::clamp( v.z(), -PlayerBehaviorComponent::MaxSpeed, PlayerBehaviorComponent::MaxSpeed ) );

		self.object.set_velocity( v );
	};

	if ( p.is_uncontrollable() )
	{
		limit_max_speed();
		return;
	}

	Vector v = self.velocity();

	if ( p.is_rocketing() )
	{
	}
	else if ( p.is_jumping )
	{
		v.set_x( v.x() * PlayerBehaviorComponent::VelocityDampingJumping );
		v.set_z( v.z() * PlayerBehaviorComponent::VelocityDampingJumping );
	}
	else
	{
		v.set_x( v.x() * PlayerBehaviorComponent::VelocityDampingNormal );
		v.set_z( v.z() * PlayerBehaviorComponent::VelocityDampingNormal );

		if ( p.is_on_ladder )
		{
			v.set_y( v.y() * PlayerBehaviorComponent::VelocityDampingLadder );
		}
	}

	if ( ! p.is_rocketing() )
	{
		Vector xz_v( v.x(), 0.f, v.z() );

		if ( xz_v.length() > PlayerBehaviorComponent::MaxRunVelocity )
		{
			xz_v /= xz_v.length() / PlayerBehaviorComponent::MaxRunVelocity;
			v.set_x( xz_v.x() );
			v.set_z( xz_v.z() );
		}
	}

	self.object.set_velocity( v );

	limit_max_speed();
}

/// 現在ジャンプ可能かどうかのフラグを更新する
void PlayerBehaviorSystem::update_jumpable( PlayerObject& self )
{
	PlayerBehaviorComponent& p = * self.behavior;

	p.is_jumpable = false;

	if ( p.action_mode == ActionMode::BALLOON || p.action_mode == ActionMode::ROCKET )
	{
		p.is_jumpable = true;
		return;
	}

	// ジャンプ直後と着地直後はジャンプできない
	if ( std::abs( self.velocity().y() ) > PlayerBehaviorComponent::JumpVelocityThreshold )
	{
		return;
	}

	p.is_jumpable = p.is_on_footing || ( p.is_on_ladder && ! p.is_facing_to_block );
}

void PlayerBehaviorSystem::update_on_footing( PlayerObject& self )
{
	const Vector center = self.body->get_center_of_mass_position();
	const float_t ray_length = PlayerBehaviorComponent::CollisionHeight * 0.5f + 0.05f;

	const float_t margin = 0.05f;
	const Vector front = self.front() * ( PlayerBehaviorComponent::CollisionDepth * 0.5f - margin );
	const Vector right = self.right() * ( PlayerBehaviorComponent::CollisionWidth * 0.5f - margin );

	// 中心 + 四隅 + 四点 の設置を調べる
	self.behavior->is_on_footing =
		check_on_footing( self, center, ray_length ) ||

		check_on_footing( self, center - right - front, ray_length ) ||
		check_on_footing( self, center + right - front, ray_length ) ||
		check_on_footing( self, center - right + front, ray_length ) ||
		check_on_footing( self, center + right + front, ray_length ) ||

		check_on_footing( self, center - right, ray_length ) ||
		check_on_footing( self, center + right, ray_length ) ||
		check_on_footing( self, center - front, ray_length ) ||
		check_on_footing( self, center + front, ray_length );
}

/// 現在ジャンプ中かどうかのフラグを更新する
void PlayerBehaviorSystem::update_jumping( PlayerObject& self )
{
	PlayerBehaviorComponent& p = * self.behavior;

	if ( p.is_jumping && self.velocity().y() < 0.f && ( p.is_on_footing || p.is_on_ladder ) )
	{
		p.is_jumping = false;
	}
}

/// このまま落下すると死亡するかどうかの状態を更新する
void PlayerBehaviorSystem::update_located_to_die( PlayerObject& self )
{
	PlayerBehaviorComponent& p = * self.behavior;

	const Vector center = self.body->get_center_of_mass_position();

	const float_t margin = 0.05f;
	const Vector front = self.front() * ( PlayerBehaviorComponent::CollisionDepth * 0.5f - margin );
	const Vector right = self.right() * ( PlayerBehaviorComponent::CollisionWidth * 0.5f - margin );

	p.is_located_on_safe = false;

	auto is_safe_below = [ & ] ( const Vector& from )
	{
		return p.last_footing_height - get_footing_height( self, from, true ) < PlayerBehaviorComponent::HeightToDie;
	};

	// 中心 + 四隅 + 四点 の設置を調べる（以前と同じく、安全な所が見つかったら残りは調べない）
	p.is_located_on_die = ! (
		is_safe_below( center ) ||

		is_safe_below( center - right - front ) ||
		is_safe_below( center + right - front ) ||
		is_safe_below( center - right + front ) ||
		is_safe_below( center + right + front ) ||

		is_safe_below( center - right ) ||
		is_safe_below( center + right ) ||
		is_safe_below( center - front ) ||
		is_safe_below( center + front ) );
}

bool PlayerBehaviorSystem::is_box_touching_block( const PlayerObject& self, const Vector& half, const Vector& offset_position ) const
{
	if ( ! context_->physics )
	{
		return false;
	}

	// 自分以外の、壁・障害物になる物に触れたか（以前の Player.cpp の WithoutMeContactResultCallback と同じ決まり。collision::is_block）
	const core::ecs::EntityManager* entity_manager = get_entity_manager();

	return context_->physics->box_contact_test( self.object.get_transform(), offset_position, half, self.body, [ entity_manager ] ( std::optional< core::ecs::EntityId > tag ) { return collision::is_block( entity_manager, tag ); } );
}

/// 障害物に直面しているかのフラグを更新する
void PlayerBehaviorSystem::update_facing_to_block( PlayerObject& self )
{
	PlayerBehaviorComponent& p = * self.behavior;

	p.is_facing_to_block = false;

	const Vector half( 0.05f, 0.05f, 0.05f );
	const float_t half_y_with_margin = core::physics::PhysicsManager::get_box_half_extents_with_margin( half ).y();

	p.is_facing_to_block = is_box_touching_block( self, half, Vector( 0.f, p.is_clambering ? -0.1f : half_y_with_margin + 0.25f, PlayerBehaviorComponent::CollisionDepth * 0.5f ) );
}

/// よじ登りが可能かのフラグを更新する
void PlayerBehaviorSystem::update_can_clamber( PlayerObject& self )
{
	PlayerBehaviorComponent& p = * self.behavior;

	p.can_clamber = false;

	if ( ! p.is_facing_to_block )
	{
		return;
	}

	if ( p.last_footing_height - self.location().y() > PlayerBehaviorComponent::MaxHeightDropForClamber )
	{
		return;
	}

	const Vector half( PlayerBehaviorComponent::CollisionWidth * 0.5f, PlayerBehaviorComponent::CollisionHeight * 0.5f, PlayerBehaviorComponent::CollisionDepth * 0.5f );

	if ( ! is_box_touching_block( self, half, Vector( 0.f, PlayerBehaviorComponent::CollisionHeight * 0.5f + 0.1f, PlayerBehaviorComponent::CollisionDepth * 0.5f ) ) )
	{
		p.can_clamber = true;
		return;
	}

	p.can_clamber = ! is_box_touching_block( self, half, Vector( 0.f, PlayerBehaviorComponent::CollisionHeight * 0.5f + 1.5f, PlayerBehaviorComponent::CollisionDepth ) );
}

/// のぞき込みが可能かのフラグを更新する
void PlayerBehaviorSystem::update_can_peer_down( PlayerObject& self )
{
	PlayerBehaviorComponent& p = * self.behavior;

	if ( ! p.is_on_footing )
	{
		p.can_peer_down = false;
		return;
	}

	p.can_peer_down = ! is_box_touching_block( self, Vector( 0.25f, 0.25f, 0.25f ), Vector( 0.f, p.eye_height, PlayerBehaviorComponent::CollisionDepth * 0.5f + p.eye_depth ) );
}

/// 石投げが可能かのフラグを更新する
void PlayerBehaviorSystem::update_can_throw( PlayerObject& self )
{
	PlayerBehaviorComponent& p = * self.behavior;

	p.can_throw = ! is_box_touching_block( self, Vector( 0.25f, 0.25f, 0.25f ), Vector( 0.f, p.eye_height, PlayerBehaviorComponent::CollisionDepth ) );
}

/// 重力を更新する
void PlayerBehaviorSystem::update_gravity( PlayerObject& self )
{
	const PlayerBehaviorComponent& p = * self.behavior;

	if ( p.action_mode == ActionMode::BALLOON || p.action_mode == ActionMode::ROCKET || ( p.is_on_ladder && ! p.is_jumping ) )
	{
		self.body->set_gravity( Vector::Zero );
	}
	else
	{
		const auto* state = self.entity->get_component< SimpleObjectComponent >();
		self.body->set_gravity( state ? state->default_gravity : Vector::Zero );
	}
}

/**
 * 足元の近くに足場があるか
 *
 * @param from レイを飛ばし始める原点
 * @param ray_length レイの長さ
 */
bool PlayerBehaviorSystem::check_on_footing( const PlayerObject& self, const Vector& from, float_t ray_length, bool include_soft_footing ) const
{
	if ( ! context_->physics )
	{
		return false;
	}

	Vector to = from + Vector( 0, -ray_length, 0 );

	return context_->physics->ray_test_closest( from, to, self.body, nullptr, make_ray_filter( get_entity_manager(), include_soft_footing ) ).hit;
}

/**
 * 指定した座標から地面までの間で、一番高い足場の高さを取得する
 *
 * @param from
 * @param include_soft_footing 風船などのやわらかいものを足場に含むフラグ
 */
float_t PlayerBehaviorSystem::get_footing_height( PlayerObject& self, const Vector& from, bool include_soft_footing ) const
{
	if ( ! context_->physics )
	{
		return 0.f;
	}

	Vector to = from;
	to.set_y( 0.f );

	const auto hit = context_->physics->ray_test_closest( from, to, self.body, nullptr, make_ray_filter( get_entity_manager(), include_soft_footing ) );

	// 当たった物の性質は、剛体の Entity の番号のタグから引く
	if ( const auto* traits = collision::find_traits( get_entity_manager(), hit.entity ) )
	{
		if ( traits->is_safe_footing )
		{
			self.behavior->is_located_on_safe = true;
		}
	}

	return ( 1.f - hit.fraction ) * from.y();
}

} // namespace blue_sky::ecs
