#pragma once

#include <cstddef>

namespace blue_sky::ecs::chase
{

/**
 * 働きかけられる物の通し番号（GlowComponent::object・FocusComponent::glow の並び）
 *
 * 並びは、品物・敵・隠れ場所・空き缶・落ちている道具・滑車。種類を足すときは、ここだけを直す
 * （以前は、置く側と光らせる側の 11 か所で、それぞれ足し算していた）
 */
struct FocusObjects
{
	std::size_t enemies = 0, hideouts = 0, cans = 0, pickups = 0, ziplines = 0;		///< 種類ごとの数

	static std::size_t item() { return 0; }
	static std::size_t enemy( std::size_t i ) { return 1 + i; }
	std::size_t hideout( std::size_t i ) const { return enemy( enemies ) + i; }
	std::size_t can( std::size_t i ) const { return hideout( hideouts ) + i; }
	std::size_t pickup( std::size_t i ) const { return can( cans ) + i; }
	std::size_t zipline( std::size_t i ) const { return pickup( pickups ) + i; }

	std::size_t get_count() const { return zipline( ziplines ); }
	std::size_t none() const { return get_count(); }		///< どれでもない（明滅はするが、見ても選ばれない物）。FocusComponent::glow の外の番号なので、引く側は大きさを確かめる
};

} // namespace blue_sky::ecs::chase
