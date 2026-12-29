#include "ChaseInputSystem.h"

#include <blue_sky/Input.h>

#include <core/ecs/EntityManager.h>

#include <Windows.h>

namespace blue_sky::ecs
{

void ChaseInputSystem::update()
{
	auto found = chase::find_game( * get_entity_manager() );
	if ( ! found ) { return; }
	auto& game = * found;
	auto& player = game.player;

	player.input = {};
	const int wheel = input_->pop_mouse_wheel_queue();    // 使わないときも、溜まらないように取り出す
	player.input.jump = input_->push( core::input::Button::JUMP );
	if ( input_->is_blocked() ) { return; }
	if ( ! game.is_playing() )
	{
		player.input.use = input_->is_key_pushed( VK_LBUTTON );    // 終わりの演出を飛ばす
		return;
	}

	player.input.wheel    = wheel;
	player.input.use      = input_->is_key_pushed( VK_LBUTTON );
	player.input.use_held = input_->is_key_down( VK_LBUTTON );
	player.input.interact = input_->is_key_pushed( VK_RBUTTON );
	player.input.run      = input_->is_key_down( VK_LSHIFT );
	player.input.forward  = input_->press( core::input::Button::UP ) && ! input_->press( core::input::Button::DOWN );
	player.input.crouch   = input_->is_key_pushed( VK_LCONTROL ) || input_->is_key_pushed( VK_CONTROL );
	player.input.lean     = ( input_->is_key_down( 'E' ) ? 1 : 0 ) - ( input_->is_key_down( 'Q' ) ? 1 : 0 );
	for ( int i = 0; i < static_cast< int >( ChaseItem::Max ); ++i )
	{
		if ( input_->is_key_pushed( '1' + i ) ) { player.input.number = i; }
	}
}

} // namespace blue_sky::ecs
