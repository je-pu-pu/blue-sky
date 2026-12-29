#include "PlayerInputSystem.h"

#include <GameObject/GameObjectContext.h>

#include <blue_sky/ecs/PlayerInventoryObject.h>
#include <blue_sky/ecs/PlayerObject.h>

#include <core/ecs/EntityManager.h>

namespace blue_sky::ecs
{

void PlayerInputSystem::update()
{
	for ( auto& i : get_component_list() )
	{
		update_player( PlayerObject( get_entity_manager()->find( i.first ) ), * std::get< PlayerInputComponent* >( i.second ), * std::get< PlayerControlComponent* >( i.second ) );
	}
}

void PlayerInputSystem::update_player( PlayerObject player, const PlayerInputComponent& input, PlayerControlComponent& control )
{
	PlayerControlComponent::Result& result = control.result;
	result = PlayerControlComponent::Result();

	const PlayerBehaviorComponent* p = player.behavior;
	const PlayerInventoryComponent* items = player.inventory;

	if ( ! player.is_valid() || ! items )
	{
		return;
	}

	using ItemType = PlayerBehaviorComponent::ItemType;
	using ActionMode = PlayerBehaviorComponent::ActionMode;

	// 上下の向きはカメラの上下の向きから決める
	player.set_pitch( -control.view.camera_rotate_x / control.view.mouse_rotation_speed );

	// 梯子では身を引き、見下ろしているときはマウスの縦の移動で身を乗り出す
	float_t eye_depth_add = 0.f;

	if ( p->is_on_ladder )
	{
		eye_depth_add = -0.05f;
	}
	else if ( control.view.camera_rotate_x > 0.f )
	{
		if ( control.view.is_mouse_look )
		{
			eye_depth_add = input.mouse_dy;
		}
	}

	player.add_eye_depth( eye_depth_add );

	if ( player.is_dead() )
	{
		result.is_dead = true;
		result.restart_requested = input.a_pushed;

		return;
	}

	bool is_moving = false;

	if ( ! p->is_ladder_step_only() )
	{
		if ( input.left )
		{
			player.side_step( -1.f );
			is_moving = true;
		}
		if ( input.right )
		{
			player.side_step( +1.f );
			is_moving = true;
		}
		if ( input.up )
		{
			player.step( +1.f );
			is_moving = true;
		}
		if ( input.down )
		{
			player.step( -1.f );
			is_moving = true;
		}
	}

	bool is_moving_on_ladder = false;

	if ( p->is_on_ladder )
	{
		if ( input.up )
		{
			player.ladder_step( +1.f );
			is_moving_on_ladder = true;
		}
		if ( input.down )
		{
			player.ladder_step( -1.f );
			is_moving_on_ladder = true;
		}
	}

	if ( ! is_moving )
	{
		player.stop();
	}

	if ( ! is_moving_on_ladder )
	{
		player.stop_ladder_step();
	}

	if ( input.a_pushed )
	{
		switch ( items->selected_item_type )
		{
			case ItemType::NONE: player.jump(); break;
			case ItemType::ROCKET: player.rocket( control.view.camera_front ); break;
			case ItemType::STONE: player.throw_stone( control.view.camera_front ); break;
			case ItemType::SCOPE:
			{
				player.switch_scope_mode();

				if ( p->action_mode == ActionMode::SCOPE )
				{
					result.scope_started = true;
				}
				break;
			}
			default: break;
		}
	}
	else if ( input.jump_pushed )
	{
		player.jump();
	}
	else if ( input.a || input.jump )
	{
		player.clamber();
	}
	else
	{
		player.stop_clamber();
	}

	if ( p->action_mode == ActionMode::SCOPE )
	{
		result.scope_wheel = input.wheel;
	}
	else
	{
		if ( input.wheel > 0 )
		{
			PlayerInventoryObject( player.entity ).select_next_item();
		}
		else if ( input.wheel < 0 )
		{
			PlayerInventoryObject( player.entity ).select_prev_item();
		}

		result.reset_fov = true;
	}

	player.add_direction_degree( input.mouse_dx * control.view.mouse_rotation_speed * control.view.rotation_speed_rate + input.hmd_delta_yaw_degree );
}

} // namespace blue_sky::ecs
