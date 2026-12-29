#pragma once

#include <core/ecs/type.h>

#include <optional>
#include <vector>

namespace core::ecs { class EntityManager; }

namespace blue_sky::ecs
{

/**
 * 当たりのイベントを受け取る側（当たりの System。テストは記録する偽物）
 */
class CollisionEventHandler
{
public:
	/// 物体 id が地面（タグの無い剛体 : 地面・ステージの当たりの形・持ち主の消えた剛体）に当たった
	virtual void on_collide_with_ground( core::ecs::EntityId id ) = 0;

	/// 物体 a と物体 b が当たった（両方とも生きていて死んでいない）
	virtual void on_collide( core::ecs::EntityId a, core::ecs::EntityId b ) = 0;

protected:
	~CollisionEventHandler() = default;
};

/**
 * 当たった組を集め、振り分けて、受け取る側に順に渡す
 *
 * 以前は ActiveObjectPhysics の当たりのコールバックが、剛体の userPointer を ActiveObject* にキャストし、
 * その場で地面・死んだ物体を見分けて on_collide_with を呼んでいた。今は物理の世界（core::physics::PhysicsManager）が返す
 * 剛体の Entity の番号のタグを集め（add_contact）、dispatch で 1 つずつ振り分けて CollisionEventHandler に渡す。
 *
 * 振り分け（classify）は渡す直前に 1 つずつ行う（以前と同じく、先に渡した当たりで死んだ物体は、後の当たりを起こさない）。
 * 集めた順に渡す（以前は見つけた順にその場で呼んでいた。順は同じ）。
 *
 * System ではなく、当たりの System（PlayerContactSystem・ContactSystem）が 1 つずつ持つ作業用の一覧
 */
class ContactEventList
{
public:
	/// 当たった組（剛体の Entity の番号のタグ。タグの無い剛体は std::nullopt）
	struct Contact
	{
		std::optional< core::ecs::EntityId > a;
		std::optional< core::ecs::EntityId > b;
	};

	/// 振り分けた結果
	enum class EventType
	{
		NONE,		///< 何も起こさない（両方とも地面・どちらかが死んでいる・消えた Entity のタグ・当たりの性質を持たない Entity）
		GROUND,		///< a が地面に当たった
		PAIR,		///< a と b が当たった
	};

	struct Event
	{
		EventType				type = EventType::NONE;
		core::ecs::EntityId		a = 0;
		core::ecs::EntityId		b = 0;
	};

private:
	std::vector< Contact > contact_list_;	///< 集めた組（集めた順）

	const core::ecs::EntityManager* entity_manager_;	///< 性質を引く先

public:
	explicit ContactEventList( const core::ecs::EntityManager* entity_manager ) : entity_manager_( entity_manager ) { }

	/// 当たった組を加える（PhysicsManager::contact_test・for_each_penetrating_contact が渡す剛体のタグ）
	void add_contact( std::optional< core::ecs::EntityId > a, std::optional< core::ecs::EntityId > b ) { contact_list_.push_back( { a, b } ); }
	void add_contact( const Contact& contact ) { contact_list_.push_back( contact ); }

	/**
	 * 集めた組を、集めた順に 1 つずつ振り分けて handler に渡し、一覧を空にする
	 *
	 * 渡した先で物体が死ぬ・加わることがある。振り分けは渡す直前に行う
	 */
	void dispatch( CollisionEventHandler& handler );

	/**
	 * 組を振り分ける（以前の ActiveObjectContactResultCallback::on_collide と同じ決まり）
	 *
	 * - 片方がタグ無し（地面）: もう片方が生きていて死んでいなければ GROUND
	 * - 両方がタグ付き : 両方とも生きていて死んでいなければ PAIR（a, b の順は集めた順のまま）
	 * - それ以外（両方タグ無し・死んでいる・消えた Entity・当たりの性質を持たない Entity）は NONE
	 *   （消えた Entity のタグは、以前なら消えた物を指すポインタだった所。何も起こさない）
	 */
	Event classify( const Contact& contact ) const;

	/// まだ渡していない組の数（テスト用）
	std::size_t debug_contact_count() const { return contact_list_.size(); }
};

} // namespace blue_sky::ecs
