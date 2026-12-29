#pragma once

#include <core/ecs/Component.h>
#include <core/math/Vector.h>

namespace blue_sky::ecs
{

/**
 * 「敵に知覚され得る対象」であることを示すタグ コンポーネント。
 *
 * 敵AI（知覚 System）は PlayerComponent 等の具体型を一切知らず、この
 * タグ＋TransformComponent を持つ実体だけを視界判定の対象にする。
 * これにより S2 知覚 / S3 敵AI を「プレイヤー/敵の型を知らない中立サービス」に保ち、
 * 上位（プレイヤー動詞）への逆依存＝循環を防ぐ（システム階層スタックの中核原則）。
 */
struct PerceivableComponent : public core::ecs::Component
{
	/// この対象が今フレーム音を発しているか（走行・道具使用など）。敵は聴覚(hears_noise)で拾う。
	bool  emitting_noise = false;

	/// 隠れていて、敵に見えも聞こえもしないか（暗がりでじっとしている など）
	bool  is_hidden = false;

	/// 足元のほかに、もう 1 か所見られる所（上半身。position からのずれ）。0 なら足元だけを見る
	/// 低い物の陰では、立つと上半身が見え、しゃがむと見えない
	core::math::Vector body_offset;

	/// さえぎる物を、この対象の所まで調べるか。false なら少し手前で止める（すぐ脇の薄い物は無視される）
	/// true なら、体を寄せた壁や薄い板の裏でも隠れられる（対象自身の剛体は通り抜ける）
	bool is_traced_to_end = false;

	/// 見える距離の割合。小さいほど、近くでないと見つからない（しゃがんでいる など）
	float visibility = 1.f;

	/// ほかの対象に気づいているなら、そちらを優先してよいか（転がった空き缶 など）。false なら、近い方に気づく
	bool is_minor = false;

	/// 音の大きさ倍率（実効可聴半径 = 敵の hearing_radius × これ）。走行=大, 忍び足=小, 花火=特大。
	float noise_loudness = 1.f;

}; // struct PerceivableComponent

} // namespace blue_sky::ecs
