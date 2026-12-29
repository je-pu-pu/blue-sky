#pragma once

#include <algorithm>
#include <cmath>
#include <vector>
#include <optional>

/**
 * 追いかけっこを試すステージ（enemy_ai_test_chase）の配置。
 *
 * 描画も物理も知らない、箱と点だけのデータ。シーン（ChaseScene）が組み立てに使い、
 * テスト（test/scene/ChaseStageLayoutTest.cpp）が「どこか 1 か所をふさいでも道が残る」ことを確かめる。
 *
 * 上から見た形（1 辺 26m。+z が北、+x が東）:
 *   外壁 → 外の環（幅 2.5m）→ 建物の帯（奥行き 5m）→ 内の環（幅 2.5m）→ 中央の建物（6m 四方）
 *   帯は、風車のようにずらした 4 本の路地で切れていて、中央から門まで真っすぐには抜けられない。
 */
namespace blue_sky::chase_stage
{

/// 上から見た長方形（m）
struct Rect
{
	float min_x, min_z, max_x, max_z;

	bool contains( float x, float z, float margin = 0.f ) const
	{
		return x > min_x - margin && x < max_x + margin && z > min_z - margin && z < max_z + margin;
	}
};

struct Point { float x, y, z; };

/// 箱の役目（色を決める）
enum class Paint
{
	OuterWall,  ///< 外壁
	Center,     ///< 中央の建物（品物がある）
	NorthEast,  ///< 北東の区画（通り抜けられる建物がある）
	SouthEast,  ///< 南東の区画
	SouthWest,  ///< 南西の区画（中庭が隠れている）
	NorthWest,  ///< 北西の区画（開始の屋根がある）
	Cover,      ///< 物陰になる木箱
	Tower,      ///< 目印の赤い塔（中央の建物の上）
	Gate,       ///< 外へ出る門
	GateDoor,   ///< 門の扉（盗むと下りて、しばらくすると開く）
	Doorway,    ///< 入れる入口の枠
	Courtyard,  ///< 中庭の床
	Trap,       ///< 触れると警報が鳴る物（赤い光・赤い床）
	Hideout,    ///< 隠れ場所（ゴミ箱・壊れた車・トタン板の陰・段ボールの束）
	StairTread, ///< 外階段の踏み板（滑り止めの模様がある鉄板）
	Iron,       ///< 外階段の鉄骨・手すり・支柱
	Chimney,    ///< 屋根の上の煙突（撃たれないための陰）
};

/// 貼る模様。Auto は Paint から決める
constexpr float storey_height = 3.2f;    ///< 建物の 1 階ぶんの高さ (m)
constexpr float window_pitch  = 2.8f;    ///< 窓の横の間隔の目安 (m)。壁の幅に、割り切れる数だけ並べる

enum class Skin { Auto, Facade, Bin, Tin, Cardboard, Car, Glass, Rubber, Metal, Lamp, Seat, Unit, ClothRed, ClothWhite, ClothYellow, Block };

struct Block
{
	Rect rect;
	float bottom;
	float top;
	Paint paint;
	bool is_solid = true;       ///< 当たりがあるか（枠や床の色は見た目だけ）
	bool blocks_path = true;    ///< 地面を歩く道をふさぐか（屋根・入口の上の壁はふさがない）
	Skin skin = Skin::Auto;
	bool is_visible = true;     ///< 描くか（板の当たりは、描かない細かい段で作る）
};

/// 屋根から屋根へ立てかけた板。上は狭くて遅く、隠れる所が無い
struct Plank
{
	Rect rect;              ///< 上から見た範囲（屋根と屋根の間だけ）
	Point low, high;        ///< 両端の、上の面の真ん中
};

/// 傾いた棒（階段の手すりと、段を支える鉄骨）。見た目だけ
struct Rail
{
	Point low, high;        ///< 両端の、上の面の真ん中
	float width, thickness, over;    ///< over : 両端から延ばす長さ
	Paint paint = Paint::Iron;
	Skin skin = Skin::Auto;
};

/// 屋根の見張りが立つ所。順に回り、着いたら yaw を中心にゆっくり見回す
struct Post
{
	Point position;
	float yaw;
	float stay;             ///< 立ち止まる時間 (s)
};

/// 触れると警報が鳴る所。警報が一度鳴ると、すべて切れる
struct Trap
{
	Rect rect;
	float top;              ///< 足元がこの高さより上なら触れない（床は跳び越せる。光は飛べば越えられる）
	const char* cause;      ///< 気づかれた理由（ログに出す）
	float bottom = -1.f;    ///< 足元がこの高さより下なら触れない（上の階にある仕掛け）
};

/// 隠れ場所の種類（中から見た形が違う。ChaseHideoutInterior.h）
enum class HideoutKind { Bin, Car, Tin, Boxes };

/// 入って隠れる所
struct Hideout
{
	const char* name;
	Rect rect;
	bool is_soft;       ///< 段ボールの束か（屋根から飛び込めて、けがをしない）
	Point inside;       ///< 隠れている間の体の位置（中に入れない箱では、すぐ脇。見えない扱いになる）
	Point exit;         ///< 出入りする位置
	float eye_height = 0.9f;    ///< 隠れている間の目の高さ（rect の真ん中から見る）
	bool has_lid = false;       ///< ふたがあり、水平より上が見えないか
	HideoutKind kind = HideoutKind::Bin;
	float floor = 0.f;          ///< 置いてある床の高さ（rect の高さの基準。inside と exit の y は、これを足した値）
};

/// 落ちている道具。拾うと増える。寄り道した所・危ない所に置く
struct Pickup
{
	enum class Kind { Stone, Firework, Smoke, Umbrella };

	Point position;    ///< y は床の高さ
	Kind kind = Kind::Stone;
};

/// 置いてあるだけの物（拾えず、当たりも無い）。町に何があったかを伝える
struct Prop
{
	enum class Kind { ClosedUmbrella, OpenUmbrella, Pot, Can, Slingshot, Firework };

	Point position;    ///< 模型の原点
	Kind kind;
	float yaw = 0.f, pitch = 0.f;
	float scale = 1.f;
};

/// 光っている物のにじみ。from と to が同じなら、点の光
struct Light
{
	Point from, to;
	float r, g, b;
	float radius;               ///< にじむ幅 (m)
	bool  is_fed_by_item = false;    ///< 品物から電気をもらっているか（盗まれると消える）
	float front = 0.f;               ///< 目の方へ出す量 (m)。厚みのある物の光が、物に埋もれないように
};

/// 光る硬貨。寄り道の先や、滑車で滑る道を教える
struct Coin
{
	static constexpr float height = 0.9f;    ///< 床から硬貨の真ん中まで

	Point position;                          ///< 硬貨の真ん中
};

/// つり下げた鐘。大きいほど、遠くまで聞こえるようにする
struct Bell
{
	Point position;             ///< つり下げる所
	float size = 1.f;           ///< 大きさ（路地の鐘が 1）
	float loudness = 2.6f;      ///< 聞こえる距離（10m の何倍か）
	float swing_yaw = 0.f;      ///< 揺れる向き（腕木に直角）
	bool  is_great = false;     ///< 低く長く響く、塔の鐘か
};

/// 敵が屋根へ上がり下りする道の両端
struct Climb
{
	enum class Kind
	{
		Walk,    ///< 階段・板を歩く
		Jump,    ///< 屋根から屋根へ跳び移る（どちらへも）
		Drop,    ///< high から low へ飛び降りる（上がれない）
	};
	Point low, high;
	Kind kind = Kind::Walk;
	std::optional< Point > via = std::nullopt;    ///< 途中で通る点
};

/// 触れると音が鳴る植木鉢。窓辺の棚や屋根の縁に置く
struct Pot
{
	Point position;             ///< 底の真ん中
	float fall_x, fall_z;       ///< 落ちていく向き
};

/// 敵 1 体の持ち場
/// ロボットの種類。見た目（色・体の大きさ・持ち物）も分ける
enum class RobotKind
{
	Gunner,        ///< 銃を撃つ : 見つけると足を止めて撃ち、弾が届かなくなると追う
	Catcher,       ///< 撃たない : 銃を持たず、少し速い足で、すぐに捕まえに来る
	Gatekeeper,    ///< 門番 : 何があっても持ち場を離れない。物音がすると、しばらくそちらへ目をそらす
};

struct EnemyPlan
{
	std::vector< Point > patrol;    ///< 歩いて回る所（見張りなら空）
	Rect area{};                    ///< 見張りが歩ける屋根の範囲
	std::vector< Post > posts;      ///< 見張りが順に立つ所。空でなければ、屋根の見張りか門番
	RobotKind kind = RobotKind::Gunner;
	float view_half_angle = 0.7854f;    ///< 見える範囲の、左右の半分の角度。見張りと門番に使う
};

/// 滑車の綱（ジップライン）。from から to へ滑り降りる。y は綱の高さ
struct Zipline
{
	Point from, to;
};

/// 高い所に渡した、体の幅ほどの細い渡り道。風に押されて揺れ、落ちたら助からない
struct Beam
{
	Rect rect;
	float top;
};

struct Layout
{
	float half = 0.f;                   ///< 外壁の内側の 1 辺の半分
	float escape_half = 0.f;            ///< ここより外へ出たら逃げ切り
	const char* goal = "";              ///< 品物のある所（画面の文に使う）
	float gate_time = 8.f;              ///< 警報で門が閉まっている時間 (s)
	float alarm_radius = 0.f;           ///< 警報や「見つけた！」の声が、ほかの敵に届く距離 (m)。0 なら全員に届く

	std::vector< Block > blocks;

	/// 門（外壁の切れ目）。北・東・西の順
	std::vector< Rect > gates;
	std::vector< Block > gate_doors;    ///< 門の扉が閉じた形（gates と同順）。壁や床の面と重ならないよう、一回り小さい

	/// 道の要所。1 つずつふさいで、別の道が残ることを確かめる
	std::vector< Rect > passages;

	std::vector< Trap > traps;
	std::vector< Block > trap_marks;    ///< 仕掛けの見た目（切れたら消す）

	std::vector< Hideout > hideouts;

	std::vector< Plank > planks;
	std::vector< Rail > rails;
	std::vector< Rect > stairs;         ///< 鉄の外階段の範囲（足音が変わる）
	std::vector< Rect > noisy_floors;   ///< 歩いても音が響く鉄板

	std::vector< Point > cans;          ///< 路地に落ちている空き缶（触れると転がる。拾って投げられる）。y は床の高さ
	std::vector< Pot > pots;
	std::vector< Block > obstacles;     ///< blocks のうち、陰にはなるが中へは入れない障害物（数えるため）
	std::vector< Pickup > pickups;      ///< 落ちている道具
	std::vector< Prop > props;          ///< 置いてあるだけの物
	std::vector< Beam > iron_floors;    ///< 鉄の橋（足音が変わる）

	Rect crawl_hole{};                  ///< しゃがまないと通れない穴（敵は通れない）
	std::vector< Rect > low_walls;      ///< しゃがむと隠れられる低い壁

	std::vector< EnemyPlan > enemies;
	std::vector< Beam > beams;
	std::vector< Light > lights;
	std::vector< Coin > coins;             ///< 光る硬貨
	std::vector< Bell > bells;
	std::vector< Zipline > ziplines;

	std::vector< Point > roof_lookouts;    ///< 敵が屋根に上がったときに、見て回る所
	std::vector< Climb > climbs;           ///< 敵が屋根へ上がり下りする道（外階段と板）
	std::vector< Point > lookouts;  ///< 屋根の上を探すときに立つ所の候補
	Point spawn;                    ///< 開始の位置（足元）
	float spawn_yaw;                ///< 開始の向き（中央を見る）
	float spawn_pitch;              ///< 開始のときに見下ろす角度 (rad)
	Point item;                     ///< 品物の中心
};

/// 歩ける範囲（外壁の内側）の 1 辺の半分
constexpr float inner_half = 13.f;

/// ここより外へ出たら逃げ切り
constexpr float escape_half = 13.8f;

/// 跳べる高さ (m)。同じ高さか低い屋根へは飛び移れるが、1m 以上高い屋根へは（0.3m までの差は、縁に乗り上げて届く）、板か階段からしか上がれない
constexpr float jump_height = 0.6f;

/// 階段の 1 段の高さと奥行き (m)。実際の外階段と同じ寸法。跳ばずに、前へ進むだけで登れる
constexpr float stair_step = 0.18f, stair_tread = 0.28f;

/// しゃがまないと通れない穴の高さと、しゃがむと隠れられる低い壁の高さ (m)。立つと頭が出る（しゃがんだ体は 0.9m、敵の目は 1.0m）
constexpr float crawl_height = 1.1f, low_wall_height = 1.05f;

/// 中央の建物の、一段低いふちの高さと、段差の位置 (m)
constexpr float center_rim_height = 2.72f, center_step_x = 1.4f, center_step_z = -1.8f;

/// 開始の展望塔の、床の高さ (m)。3m ずつの段を下りれば、けがをせずに屋根（3m）へ着く
constexpr float lookout_height = 12.f;

/// 外壁の高さ。外へは門からだけ出る
constexpr float outer_height = 14.f;

namespace detail
{

enum class Side { North, East, South, West };

struct Door { Side side; float from, to; };

constexpr float wall_thickness = 0.4f;
constexpr float door_height    = 2.4f;
constexpr float roof_thickness = 0.3f;

inline void add( Layout& l, const Rect& r, float top, Paint paint, Skin skin = Skin::Auto )
{
	l.blocks.push_back( { r, 0.f, top, paint, true, true, skin } );
}

/// 柱や枠の箱 : 当たりがあり、通り抜けられない（道をふさぐほどの大きさではないので、歩ける所の計算には入れない）
inline void add_pillar( Layout& l, const Rect& r, float bottom, float top, Paint paint )
{
	l.blocks.push_back( { r, bottom, top, paint, true, false } );
}

/// 見た目だけの箱（当たりも、道への影響も無い）
inline void add_mark( Layout& l, const Rect& r, float bottom, float top, Paint paint )
{
	l.blocks.push_back( { r, bottom, top, paint, false, false } );
}

/// 入口の枠（左右の柱と上の梁）を、壁から少し出して付ける
inline void add_door_frame( Layout& l, const Rect& opening, float height = door_height, float base = 0.f )
{
	const float foot = base > 0.f ? base - 0.012f : 0.f;    // 上の階では、枠の底を床の面とずらす
	constexpr float out = 0.08f, width = 0.15f, into = 0.02f;    // into : 壁の中へ少し入れて、面が重ならないようにする
	const bool along_x = ( opening.max_x - opening.min_x ) > ( opening.max_z - opening.min_z );
	Rect a = opening, b = opening, top = opening;

	if ( along_x )
	{
		a.min_z = b.min_z = top.min_z = opening.min_z - out;
		a.max_z = b.max_z = top.max_z = opening.max_z + out;
		a.min_x = top.min_x = opening.min_x - into;
		b.max_x = top.max_x = opening.max_x + into;
		a.max_x = opening.min_x + width;
		b.min_x = opening.max_x - width;
	}
	else
	{
		a.min_x = b.min_x = top.min_x = opening.min_x - out;
		a.max_x = b.max_x = top.max_x = opening.max_x + out;
		a.min_z = top.min_z = opening.min_z - into;
		b.max_z = top.max_z = opening.max_z + into;
		a.max_z = opening.min_z + width;
		b.min_z = opening.max_z - width;
	}

	add_pillar( l, a, foot, base + height, Paint::Doorway );
	add_pillar( l, b, foot, base + height, Paint::Doorway );
	add_mark( l, top, base + height - width, base + height + 0.05f, Paint::Doorway );
}

/// 中に入れる建物。入口は各辺に 1 つまで。hole があれば屋根に穴を開ける
inline void add_building( Layout& l, const Rect& r, float height, Paint paint, const std::vector< Door >& doors, const Rect* hole = nullptr )
{
	const float t = wall_thickness;

	for ( const Side side : { Side::North, Side::East, Side::South, Side::West } )
	{
		const bool along_x = ( side == Side::North || side == Side::South );
		Rect wall = r;

		if ( side == Side::North ) { wall.min_z = r.max_z - t; }
		if ( side == Side::South ) { wall.max_z = r.min_z + t; }
		if ( side == Side::East )  { wall.min_x = r.max_x - t; wall.min_z += t; wall.max_z -= t; }
		if ( side == Side::West )  { wall.max_x = r.min_x + t; wall.min_z += t; wall.max_z -= t; }

		const Door* door = nullptr;
		for ( const auto& d : doors ) { if ( d.side == side ) { door = & d; } }

		if ( ! door )
		{
			add( l, wall, height, paint );
			continue;
		}

		Rect before = wall, after = wall, opening = wall;
		if ( along_x ) { before.max_x = opening.min_x = door->from; after.min_x = opening.max_x = door->to; }
		else           { before.max_z = opening.min_z = door->from; after.min_z = opening.max_z = door->to; }

		add( l, before, height, paint );
		add( l, after,  height, paint );
		l.blocks.push_back( { opening, door_height, height, paint, true, false } );   // 入口の上の壁
		add_door_frame( l, opening );
		l.passages.push_back( opening );
	}

	auto roof = [&] ( const Rect& part ) { l.blocks.push_back( { part, height, height + roof_thickness, paint, true, false } ); };

	if ( hole )
	{
		roof( { r.min_x, r.min_z, r.max_x, hole->min_z } );
		roof( { r.min_x, hole->max_z, r.max_x, r.max_z } );
		roof( { r.min_x, hole->min_z, hole->min_x, hole->max_z } );
		roof( { hole->max_x, hole->min_z, r.max_x, hole->max_z } );
	}
	else
	{
		roof( r );
	}
}

/// 中央の建物。北と南に入口があり、屋根に穴が開いている。step_x より東と step_z より南は、屋根が一段低い
inline void add_center_building( Layout& l, const Rect& r, float step_x, float step_z, const Rect& hole )
{
	constexpr float t = wall_thickness, high = 4.f, low = center_rim_height - roof_thickness, door_from = -1.f, door_to = 1.f, riser = 0.3f;
	const Paint paint = Paint::Center;

	// 北と西の壁は、低い所と高い所に分かれる
	add( l, { r.min_x, r.max_z - t, door_from, r.max_z }, high, paint );
	add( l, { door_to, r.max_z - t, step_x, r.max_z },    high, paint );
	add( l, { step_x, r.max_z - t, r.max_x, r.max_z },    low,  paint );
	add( l, { r.min_x, step_z, r.min_x + t, r.max_z - t }, high, paint );
	add( l, { r.min_x, r.min_z + t, r.min_x + t, step_z }, low,  paint );
	add( l, { r.min_x, r.min_z, door_from, r.min_z + t }, low, paint );
	add( l, { door_to, r.min_z, r.max_x, r.min_z + t },   low, paint );
	add( l, { r.max_x - t, r.min_z + t, r.max_x, r.max_z - t }, low, paint );

	auto over = [&] ( const Rect& part, float bottom, float top ) { l.blocks.push_back( { part, bottom, top, paint, true, false } ); };
	over( { door_from, r.max_z - t, door_to, r.max_z }, door_height, high );    // 北の入口の上の壁

	// 段差の壁
	over( { r.min_x + t, step_z, step_x, step_z + riser },            low, high );
	over( { step_x - riser, step_z + riser, step_x, r.max_z - t },    low, high );

	// 高い屋根（穴がある）と、低いふち
	over( { r.min_x, step_z, step_x, hole.min_z },            high, high + roof_thickness );
	over( { r.min_x, hole.max_z, step_x, r.max_z },           high, high + roof_thickness );
	over( { r.min_x, hole.min_z, hole.min_x, hole.max_z },    high, high + roof_thickness );
	over( { hole.max_x, hole.min_z, step_x, hole.max_z },     high, high + roof_thickness );
	over( { r.min_x, r.min_z, r.max_x, step_z }, low, center_rim_height );
	over( { step_x, step_z, r.max_x, r.max_z },  low, center_rim_height );

	for ( const Rect& opening : { Rect{ door_from, r.max_z - t, door_to, r.max_z }, Rect{ door_from, r.min_z, door_to, r.min_z + t } } )
	{
		add_door_frame( l, opening );
		l.passages.push_back( opening );
	}
}

/// 開始の所で、目の前の木箱に石を載せる
inline void add_first_stones( Layout& l, float x, float floor, float z )
{
	constexpr float size = 0.24f, height = 0.42f;
	l.blocks.push_back( { { x - size, z - size, x + size, z + size }, floor, floor + height, Paint::Cover, true, false } );
	l.pickups.push_back( { { x, floor + height, z }, Pickup::Kind::Stone } );
}

/// 落ちるのを防ぐ低い手すり。見下ろす邪魔にならない高さ（ひざ）で、歩いては越えられず、跳べば越えられる。line は、屋根のふちに沿う細長い範囲
inline void add_guard( Layout& l, const Rect& line, float floor )
{
	constexpr float height = 0.45f;
	l.blocks.push_back( { line, floor + height - 0.05f, floor + height, Paint::Iron, true, false } );

	constexpr float post = 0.03f;
	const float dx = line.max_x - line.min_x, dz = line.max_z - line.min_z;
	const float x = ( line.min_x + line.max_x ) * 0.5f, z = ( line.min_z + line.max_z ) * 0.5f;
	const int count = static_cast< int >( std::ceil( ( std::max )( dx, dz ) / 1.3f ) );
	for ( int i = 0; i <= count; ++i )
	{
		const float k = ( static_cast< float >( i ) / count - 0.5f ) * 0.96f;
		const float px = dx > dz ? x + dx * k : x, pz = dx > dz ? z : z + dz * k;
		l.blocks.push_back( { { px - post, pz - post, px + post, pz + post }, floor, floor + height - 0.02f, Paint::Iron, false, false } );
	}
}

/// 板を渡す。見た目は傾いた 1 枚（シーンが作る）、当たりは描かない細かい段（傾いた面だと滑り落ちるため）
inline void add_plank( Layout& l, const Rect& r, const Point& low, const Point& high )
{
	l.planks.push_back( { r, low, high } );

	const bool along_x = std::abs( high.x - low.x ) > std::abs( high.z - low.z );
	const float rise = high.y - low.y;
	const int count = static_cast< int >( std::ceil( rise / 0.08f ) );
	for ( int i = 0; i < count; ++i )
	{
		const float a = static_cast< float >( i ) / count, b = static_cast< float >( i + 1 ) / count;
		Rect part = r;
		if ( along_x ) { const float p = low.x + ( high.x - low.x ) * a, q = low.x + ( high.x - low.x ) * b; part.min_x = ( std::min )( p, q ); part.max_x = ( std::max )( p, q ); }
		else           { const float p = low.z + ( high.z - low.z ) * a, q = low.z + ( high.z - low.z ) * b; part.min_z = ( std::min )( p, q ); part.max_z = ( std::max )( p, q ); }
		const float top = low.y + rise * b;
		l.blocks.push_back( { part, top - 0.14f, top, Paint::Doorway, true, false, Skin::Auto, false } );
	}
}

/// 鉄の外階段。start から、x か z の大きい方へ上がる。段の数は高さから、長さは段の数から決まる。上の段の高さが屋根と同じになる
/// base : 上りはじめる床の高さ。段の裏は空いている（見た目も当たりも、薄い踏み板だけ）。rail_side : 手すりを付ける側（進む向きに直角な軸の、-1 か 1）
inline void add_stairs( Layout& l, float start, float side_min, float side_max, float height, bool along_x, int rail_side, float base = 0.f )
{
	constexpr float plate = 0.04f, nosing = 0.025f, post = 0.025f;    // 踏み板の厚さ・縁の出（段鼻）・支柱の太さの半分
	const int count = static_cast< int >( std::ceil( height / stair_step ) );
	const float rise = height / count;
	auto make_rect = [&] ( float from, float to, float a, float b ) { return along_x ? Rect{ from, a, to, b } : Rect{ a, from, b, to }; };

	l.stairs.push_back( make_rect( start, start + stair_tread * count, side_min, side_max ) );

	for ( int i = 0; i < count; ++i )
	{
		const float from = start + stair_tread * i, top = base + rise * ( i + 1 );
		l.blocks.push_back( { make_rect( from - nosing, from + stair_tread, side_min + 0.03f, side_max - 0.03f ), top - plate, top, Paint::StairTread, true, base < 0.01f } );
	}

	auto make_point = [&] ( float i, float up, float side ) { const float p = start + stair_tread * ( i + 0.5f ), y = base + rise * ( i + 1.f ) + up; return along_x ? Point{ p, y, side } : Point{ side, y, p }; };

	// 段を両側から支える、斜めの鉄骨
	const float last = count - 1.f;
	for ( const float side : { side_min + 0.02f, side_max - 0.02f } ) { l.rails.push_back( { make_point( 0.f, 0.05f, side ), make_point( last, 0.05f, side ), 0.05f, 0.26f, 0.12f } ); }

	// 手すり : 段の鼻から 0.9m の高さに沿う棒 2 本と、4 段ごとの支柱。壁の側は壁があるので付けない
	const float side = rail_side > 0 ? side_max - 0.02f : side_min + 0.02f;
	for ( const float up : { 0.9f, 0.5f } ) { l.rails.push_back( { make_point( 0.f, up, side ), make_point( last, up, side ), 0.05f, 0.05f, 0.1f } ); }
	auto add_post = [&] ( float i, float bottom, float up )
	{
		const Point p = make_point( i, up, side );
		l.blocks.push_back( { { p.x - post, p.z - post, p.x + post, p.z + post }, bottom < 0.f ? p.y - up : bottom, p.y, Paint::Iron, false, false } );
	};
	for ( float i = 0.f; i < last; i += 4.f ) { add_post( i, -1.f, 0.88f ); }
	add_post( last, -1.f, 0.88f );

	// 地面から鉄骨を支える柱
	for ( const float i : { last * 0.55f, last - 0.3f } ) { add_post( i, base, -0.12f ); }
}

} // namespace detail

inline Layout make_layout()
{
	using namespace detail;

	Layout l;
	l.half = inner_half;
	l.escape_half = escape_half;
	l.goal = "赤い塔の下の建物";

	// --- 外壁 ---
	constexpr float w0 = inner_half, w1 = inner_half + 0.6f;

	// 門は離れた 3 か所。北は中央から近いが見通しがよく、西は遠いが物陰と中庭の近道がある
	const Rect north_gate = {  6.5f,   w0,   9.0f,  w1   };
	const Rect east_gate  = {  w0,   -9.0f,  w1,   -6.5f };
	const Rect west_gate  = { -w1,   -9.0f, -w0,   -6.5f };
	l.gates = { north_gate, east_gate, west_gate };

	add( l, { -w1, w0, north_gate.min_x, w1 }, outer_height, Paint::OuterWall );
	add( l, { north_gate.max_x, w0, w1, w1 },  outer_height, Paint::OuterWall );
	add( l, { -w1, -w1, w1, -w0 },             outer_height, Paint::OuterWall );
	add( l, { w0, -w0, w1, east_gate.min_z },  outer_height, Paint::OuterWall );
	add( l, { w0, east_gate.max_z, w1, w0 },   outer_height, Paint::OuterWall );
	add( l, { -w1, -w0, -w0, west_gate.min_z }, outer_height, Paint::OuterWall );
	add( l, { -w1, west_gate.max_z, -w0, w0 },  outer_height, Paint::OuterWall );

	for ( const auto& g : l.gates )
	{
		const bool along_x = ( g.max_x - g.min_x ) > ( g.max_z - g.min_z );
		constexpr float inset = 0.12f;
		const Rect r = along_x ? Rect{ g.min_x, g.min_z + inset, g.max_x, g.max_z - inset } : Rect{ g.min_x + inset, g.min_z, g.max_x - inset, g.max_z };
		l.gate_doors.push_back( { r, 0.f, outer_height - 0.1f, Paint::GateDoor } );
	}

	// 門の両脇の緑の柱（外壁より高く、どこからでも見える）と、外の緑の床
	for ( const auto& g : l.gates )
	{
		const bool along_x = ( g.max_x - g.min_x ) > ( g.max_z - g.min_z );
		constexpr float width = 0.5f, out = 0.15f, height = 15.5f;
		if ( along_x )
		{
			add_pillar( l, { g.min_x - width, g.min_z - out, g.min_x + 0.04f, g.max_z + out }, 0.f, height, Paint::Gate );
			add_pillar( l, { g.max_x - 0.04f, g.min_z - out, g.max_x + width, g.max_z + out }, 0.f, height, Paint::Gate );
			add_mark( l, { g.min_x + 0.02f, g.min_z + 0.02f, g.max_x - 0.02f, g.max_z + 4.f }, 0.f, 0.03f, Paint::Gate );
		}
		else
		{
			const float side = g.min_x > 0.f ? 1.f : -1.f;
			add_pillar( l, { g.min_x - out, g.min_z - width, g.max_x + out, g.min_z + 0.04f }, 0.f, height, Paint::Gate );
			add_pillar( l, { g.min_x - out, g.max_z - 0.04f, g.max_x + out, g.max_z + width }, 0.f, height, Paint::Gate );
			add_mark( l, { side > 0.f ? g.min_x + 0.02f : g.min_x - 4.f, g.min_z + 0.02f, side > 0.f ? g.max_x + 4.f : g.max_x - 0.02f, g.max_z - 0.02f }, 0.f, 0.03f, Paint::Gate );
		}
	}

	// --- 中央の建物。入り方は 3 つ : 北の入口・南の入口・屋根の穴 ---
	// 南と東のふちは一段低い。開始の展望塔から、向こう側の道を歩く敵が見えるようにするため
	const Rect hole = { -2.3f, -1.f, -0.6f, 1.f };
	add_center_building( l, { -3.f, -3.f, 3.f, 3.f }, center_step_x, center_step_z, hole );
	add( l, { 0.6f, -0.35f, 1.3f, 0.35f }, 0.9f, Paint::Cover );                                      // 品物の台
	l.blocks.push_back( { { 1.75f, -0.6f, 2.85f, 0.6f }, center_rim_height, 18.f, Paint::Tower, true, false } );      // 赤い塔（屋根の上）
	add( l, { -2.5f, 0.1f, -1.4f, 1.1f }, 1.2f, Paint::Cover );                                         // 天井の穴の下の木箱（ここへ下りれば、けがをしない）
	l.item = { 0.95f, 1.3f, 0.f };

	// --- 北東 : 通り抜けられる建物（北・東・西に入口）と、その南の高い建物 ---
	add_building( l, { 3.5f, 5.5f, 10.5f, 10.5f }, 4.f, Paint::NorthEast,
		{ { Side::North, 4.5f, 6.5f }, { Side::East, 6.5f, 8.5f }, { Side::West, 7.f, 9.f } } );
	add( l, { 5.5f, -1.f, 10.5f, 5.5f }, 4.3f, Paint::NorthEast, Skin::Facade );

	// --- 南東 ---
	add( l, { 5.5f, -10.5f, 10.5f, -3.5f }, 4.3f, Paint::SouthEast, Skin::Facade );
	add( l, { -1.f, -10.5f, 5.5f, -5.5f },  3.5f, Paint::SouthEast, Skin::Facade );

	// --- 南西 : 中庭を囲む。内の環（東）からも外の環（西）からも、入ってすぐ曲がるので中庭は見えない ---
	// 内の環から中庭を抜けると、西の門の近くへ出る（近道）
	constexpr float sw = 4.6f;
	add( l, { -10.5f, -10.5f, -3.5f, -9.5f }, sw, Paint::SouthWest );
	add( l, { -6.f, -9.5f, -3.5f, -5.5f },    sw, Paint::SouthWest );
	l.crawl_hole = { -10.5f, -8.7f, -10.1f, -7.5f };    // 中庭から西の門のすぐ前へ。しゃがまないと通れず、敵は通れない
	add( l, { -10.5f, -9.5f, -10.1f, l.crawl_hole.min_z }, sw, Paint::SouthWest );
	add( l, { -10.5f, l.crawl_hole.max_z, -10.1f, -5.2f }, sw, Paint::SouthWest );
	l.blocks.push_back( { l.crawl_hole, crawl_height, sw, Paint::SouthWest, true, true } );    // 道をふさぐ扱いにして、敵を通さない
	add_door_frame( l, l.crawl_hole, crawl_height );
	add( l, { -8.4f, -6.f, -8.f, -3.5f },     sw, Paint::SouthWest );    // 2 本の入口の間の仕切り
	add( l, { -10.5f, -3.5f, -8.f, 1.f },     sw, Paint::SouthWest );
	add( l, { -8.f, -2.f, -5.5f, 1.f },       sw, Paint::SouthWest );
	add( l, { -6.f, -5.5f, -5.5f, -4.f },     sw, Paint::SouthWest );
	add( l, { -7.4f, -8.f, -6.f, -7.6f }, 1.9f, Paint::Cover );             // 中庭のついたて（裏に隠れられる）
	add_mark( l, { -10.12f, -9.52f, -5.98f, -5.98f }, 0.f, 0.03f, Paint::Courtyard );

	// --- 北西 : 開始の屋根。低いので、飛び降りても無傷 ---
	add( l, { -10.5f, 3.5f, -5.5f, 10.5f }, 3.f, Paint::NorthWest, Skin::Facade );
	add( l, { -5.5f, 5.5f, 1.f, 10.5f },    3.f, Paint::NorthWest, Skin::Facade );

	// 展望塔 : 開始の位置。中央寄りの角に立つと、中央の建物のまわりの 4 辺と屋根の見張りが見える
	// 北へ 9m・6m と段になっていて、西の屋根（3m）へ下りる。9m の段の下は通り抜けられる（敵も、屋根の東西を行き来する）。一度下りたら、上へは戻れない
	auto tower = [&] ( const Rect& r, float bottom, float top ) { l.blocks.push_back( { r, bottom, top, Paint::NorthWest, true, false, Skin::Facade } ); };
	tower( { -8.f, 3.5f, -5.5f, 6.2f },  3.f,  lookout_height );
	tower( { -8.f, 6.2f, -5.5f, 8.3f },  5.4f, lookout_height - 3.f );
	tower( { -8.f, 8.3f, -5.5f, 10.5f }, 3.f,  lookout_height - 6.f );
	add_guard( l, { -7.98f, 3.52f, -5.52f, 3.57f },  lookout_height );
	add_guard( l, { -5.57f, 3.59f, -5.52f, 6.18f },  lookout_height );
	add_guard( l, { -7.98f, 3.59f, -7.93f, 6.18f },  lookout_height );
	add_guard( l, { -6.7f, 6.13f, -5.59f, 6.18f },   lookout_height );    // 下りる口は、西半分だけ開ける
	add_guard( l, { -7.98f, 6.22f, -7.93f, 8.1f },   lookout_height - 3.f );

	// 東側は、体が隠れる壁。下りる途中の姿が、屋根の見張りから見えないように
	tower( { -5.65f, 6.2f, -5.5f, 8.3f },    lookout_height - 3.f, lookout_height - 1.4f );
	tower( { -5.65f, 8.3f, -5.5f, 10.35f },  lookout_height - 6.f, lookout_height - 2.f );    // 上の段から落ちてくる姿も隠れる高さ

	// 下りる口の正面の壁。走って飛び出しても、段を飛び越えて下まで落ちないように受け止める。口は互い違いで、9m の段は東半分から、6m の段は西から下りる
	tower( { -8.f, 8.15f, -6.7f, 8.3f },     lookout_height - 3.f, lookout_height - 0.4f );
	tower( { -8.f, 10.35f, -5.5f, 10.5f },   lookout_height - 6.f, lookout_height - 3.4f );
	tower( { -10.5f, 8.1f, -10.35f, 10.5f }, 3.f, 5.6f );

	// --- 木箱（人が隠れる高さ）。西と南に多く、北には置かない＝近い北の門は見通しがよい ---
	constexpr float ch = 1.7f;
	add( l, { -13.f, 2.5f, -12.3f, 3.7f },    ch, Paint::Cover );
	add( l, { -13.f, 8.f, -12.3f, 9.2f },     ch, Paint::Cover );
	add( l, { -5.f, -13.f, -3.8f, -12.3f },   ch, Paint::Cover );
	add( l, { 3.f, -11.2f, 4.2f, -10.5f },    ch, Paint::Cover );
	add( l, { 5.f, -13.f, 6.2f, -12.3f },     ch, Paint::Cover );
	add( l, { 12.3f, 5.f, 13.f, 6.2f },       ch, Paint::Cover );
	add( l, { 4.8f, 2.f, 5.5f, 3.f },         ch, Paint::Cover );

	// --- 低い壁。しゃがめば隠れて弾も防げるが、立つと頭が出る。回り込まれる・屋根から見られると隠れられない ---
	l.low_walls = {
		{ -3.4f, 4.6f, -0.8f, 4.72f },       // 中央の建物の北。巡回する敵のすぐ横を、壁との間を通って抜けられる
		{ -11.5f, -5.9f, -10.5f, -5.78f },   // 西の環。西の門へ走る途中の陰
		{ 7.5f, -11.5f, 7.62f, -10.5f },     // 南の環。東の門へ走る途中の陰
		{ 2.2f, 10.5f, 2.32f, 11.5f },       // 北の環。見通しのよい北の門の手前
	};
	for ( const auto& r : l.low_walls ) { add( l, r, low_wall_height, Paint::Chimney ); }

	// --- 仕掛け。近い・楽な道ほど鳴りやすくする ---
	auto beam  = [&] ( const Rect& r ) { for ( const float y : { 0.3f, 0.9f, 1.5f, 2.1f } ) { l.trap_marks.push_back( { r, y, y + 0.05f, Paint::Trap, false, false } ); } };
	auto plate = [&] ( const Rect& r, const char* cause )
	{
		l.traps.push_back( { r, 0.25f, cause } );
		l.trap_marks.push_back( { r, 0.f, 0.05f, Paint::Trap, false, false } );
	};

	// 北の入口（開始の屋根から近い）: 必ず通る光のセンサー
	l.traps.push_back( { { -1.f, 2.5f, 1.f, 3.1f }, 2.4f, "北の入口のセンサー" } );
	beam( { -1.f, 2.78f, 1.f, 2.83f } );

	// 南の入口 : 床スイッチが 2 枚。右へ寄ってから左へ回れば踏まない
	plate( { -1.f, -3.f, 0.2f, -2.4f }, "南の入口の床スイッチ" );
	plate( { -1.3f, -1.6f, 2.6f, -1.f }, "南の入口の床スイッチ" );

	// 北の門（近い）: 門を囲む光のセンサー。東と西の門（遠い）には無い
	l.traps.push_back( { { 5.9f, 11.7f, 9.6f, 13.f }, 2.4f, "北の門のセンサー" } );
	beam( { 5.9f, 11.7f, 9.6f, 11.75f } );
	beam( { 5.9f, 11.7f, 5.95f, 13.f } );
	beam( { 9.55f, 11.7f, 9.6f, 13.f } );

	// 中庭（西の門への近道）: 出口に床スイッチが 1 枚。壁に寄れば踏まない
	plate( { -10.1f, -6.3f, -9.3f, -5.5f }, "中庭の床スイッチ" );

	// --- 隠れ場所。入る所を見られていなければ、そばを通られても見つからない ---
	// 近いものほど、敵の巡回路に面している。段ボールの束は屋根の縁のすぐ下に置き、飛び込めるようにする
	auto part = [&] ( const Rect& r, float bottom, float top, bool is_solid, bool blocks_path, Skin skin ) { l.blocks.push_back( { r, bottom, top, Paint::Hideout, is_solid, blocks_path, skin } ); };

	// ゴミ箱 : ふたの隙間から、水平より下だけが見える。見通しのよい所（内の環）と、壁に挟まれた所（南の路地）で、難しさを比べる
	auto bin = [&] ( const Rect& r, const Point& exit )
	{
		part( { r.min_x + 0.03f, r.min_z + 0.03f, r.max_x - 0.03f, r.max_z - 0.03f }, 0.f, 1.2f, true, true, Skin::Bin );
		part( r, 1.2f, 1.32f, true, false, Skin::Tin );
		const float x = ( r.min_x + r.max_x ) * 0.5f, z = ( r.min_z + r.max_z ) * 0.5f;
		part( { x - 0.18f, z - 0.05f, x + 0.18f, z + 0.05f }, 1.3f, 1.39f, false, false, Skin::Metal );    // ふたの取っ手
		l.hideouts.push_back( { "ゴミ箱", r, false, exit, exit, 1.05f, true, HideoutKind::Bin } );
	};
	bin( { -5.5f, -1.15f, -4.5f, -0.05f }, { -5.f, 0.05f, 0.5f } );
	bin( { -2.f, -8.6f, -1.f, -7.5f },     { -2.6f, 0.05f, -8.05f } );

	// 壊れた車（南の環。遠いが、ふだんの巡回は来ない）
	part( { -1.3f, -13.f, 1.3f, -12.f },   0.15f, 0.8f, true, true, Skin::Car );
	part( { -0.8f, -12.9f, 0.7f, -12.1f },  0.78f, 1.3f, true, false, Skin::Glass );
	part( { -0.84f, -12.94f, 0.74f, -12.06f }, 1.3f, 1.36f, true, false, Skin::Metal );    // 屋根
	for ( const float x : { -0.91f, 0.91f } ) { part( { x - 0.2f, -12.95f, x + 0.2f, -11.97f }, 0.f, 0.4f, false, false, Skin::Rubber ); }    // 車輪
	for ( const float x : { -1.3f, 1.3f } )
	{
		part( { x - 0.06f, -12.97f, x + 0.06f, -12.03f }, 0.2f, 0.36f, false, false, Skin::Metal );    // バンパー
		part( { x - 0.015f, -12.93f, x + 0.015f, -12.07f }, 0.40f, 0.75f, false, false, Skin::Tin );    // 前と後ろの面
		for ( const float z : { -12.8f, -12.2f } ) { part( { x - 0.03f, z - 0.1f, x + 0.03f, z + 0.1f }, 0.46f, 0.62f, false, false, Skin::Lamp ); }
	}
	l.hideouts.push_back( { "壊れた車", { -1.3f, -13.f, 1.3f, -12.f }, false, { 0.f, 0.05f, -11.3f }, { 0.f, 0.05f, -11.3f }, 0.9f, false, HideoutKind::Car } );

	// トタン板の陰（北東の建物の奥）。壁と板の間に入り、板の間と脇から外を見る。中から見るのも、この板そのもの
	part( { 9.1f, 9.f, 9.56f, 9.06f }, 0.f, 1.9f, true, true, Skin::Tin );
	part( { 9.65f, 9.08f, 10.1f, 9.14f }, 0.f, 2.1f, true, true, Skin::Tin );
	l.hideouts.push_back( { "トタン板の陰", { 9.1f, 9.f, 10.1f, 10.1f }, false, { 9.6f, 0.05f, 9.65f }, { 8.6f, 0.05f, 9.5f }, 1.4f, false, HideoutKind::Tin } );

	// 段ボールの束。敵はよけて歩き、人は入れる（当たりは無い）
	auto boxes = [&] ( const Rect& r, const Point& exit )
	{
		const float d = ( r.max_z - r.min_z ) / 3.f;
		// 下の段は 3 箱、上に 3 箱（大きさをずらして積む）
		for ( int i = 0; i < 3; ++i ) { part( { r.min_x + 0.02f * i, r.min_z + d * i + 0.01f, r.max_x - 0.03f * ( 2 - i ), r.min_z + d * ( i + 1 ) - 0.01f }, 0.f, 0.7f - 0.04f * i, false, true, Skin::Cardboard ); }
		part( { r.min_x + 0.05f, r.min_z + 0.1f, r.max_x - 0.15f, r.min_z + d }, 0.7f, 1.15f, false, false, Skin::Cardboard );
		part( { r.min_x + 0.12f, r.min_z + d + 0.1f, r.max_x - 0.05f, r.min_z + d * 2.f }, 0.66f, 1.35f, false, false, Skin::Cardboard );
		part( { r.min_x + 0.03f, r.min_z + d * 2.f + 0.15f, r.max_x - 0.2f, r.max_z - 0.05f }, 0.62f, 1.05f, false, false, Skin::Cardboard );
		l.hideouts.push_back( { "段ボールの束", r, true, { ( r.min_x + r.max_x ) * 0.5f, 0.05f, ( r.min_z + r.max_z ) * 0.5f }, exit, 0.9f, false, HideoutKind::Boxes } );
	};
	boxes( { -13.f, -2.4f, -12.f, 0.2f }, { -11.5f, 0.05f, -1.1f } );    // 西の環。南西の屋根（4.6m）の下
	boxes( { 12.f, -1.f, 13.f, 1.6f },    { 11.5f, 0.05f, 0.3f } );      // 東の環。北東の屋根（4.3m）の下。普通に落ちるとけがをする高さ

	// --- 屋根の煙突 ---
	auto chimney = [&] ( const Rect& r, float roof ) { l.blocks.push_back( { r, roof, roof + 1.8f, Paint::Chimney, true, false } ); };
	chimney( { -9.6f, -1.8f, -8.7f, -0.9f }, sw );
	chimney( { 7.5f, -7.5f, 8.4f, -6.6f },   4.3f );
	chimney( { 6.5f, 7.5f, 7.4f, 8.4f },     4.3f );
	chimney( { 7.6f, 1.8f, 8.5f, 2.7f },     4.3f );
	chimney( { -4.f, 7.6f, -3.1f, 8.5f },    3.f );

	// --- 高い道。上がるには手間が、渡るには危険がある。下りは、低い屋根へなら跳べる ---
	// 板 : 開始の屋根 → 中央の屋根（天井の穴へ。見張りから丸見え）／ 開始の屋根 → 北東の屋根（見張りの後ろへ回れる）／ 南の屋根 → 南西の屋根（西の門の上へ）
	add_plank( l, { -2.f, 3.f, -1.2f, 5.5f },      { -1.6f, 3.f, 5.5f },   { -1.6f, 4.3f, 3.f } );
	add_plank( l, { 1.f, 8.8f, 3.5f, 9.6f },       { 1.f, 3.f, 9.2f },     { 3.5f, 4.3f, 9.2f } );
	add_plank( l, { -3.5f, -7.4f, -1.f, -6.6f },   { -1.f, 3.5f, -7.f },   { -3.5f, 4.6f, -7.f } );

	// 外階段。どちらも、跳ばずに前へ進むだけで登れる（1 段の高さ 18cm・奥行き 28cm）
	// 東 : 東の門のそばから、南東の屋根へ　／　南 : 中央の建物の南の入口の前から、南の屋根へ
	add_stairs( l, -10.4f, 10.5f, 11.4f, 4.3f, false, 1 );
	add_stairs( l, -0.15f, -5.5f, -4.7f, 3.5f, true, 1 );
	l.blocks.push_back( { { 4.7f, -8.2f, 5.5f, -7.2f }, 3.5f, 3.9f, Paint::Cover, true, false } );    // 南の屋根から、0.8m 高い南東の屋根へ上がる踏み台

	// 鉄板 : 近道の路地に敷いてある。歩いても響くので、跳び越すか、遠回りする
	l.noisy_floors = { { 1.f, 6.6f, 3.5f, 8.2f }, { 6.6f, -3.5f, 8.2f, -1.f } };
	for ( const auto& r : l.noisy_floors ) { l.blocks.push_back( { { r.min_x + 0.03f, r.min_z, r.max_x - 0.03f, r.max_z }, 0.f, 0.04f, Paint::Cover, false, false, Skin::Tin } ); }

	// --- 触れると音が鳴る物。近道に多く、遠回りの道には少ない。どれも、よく見れば避けられる ---
	l.cans = {
		{ -0.45f, 0.f, 4.95f }, { 2.6f, 0.f, 4.0f },                             // 中央の建物の北（いちばん近い入口の前）
		{ 1.45f, 0.f, 9.2f }, { 2.9f, 0.f, 9.9f }, { 5.0f, 0.f, 11.2f },         // 北の路地 → 北の門
		{ 9.3f, 0.f, -2.8f }, { 6.2f, 0.f, -1.5f },                              // 東の路地 → 東の門
		{ 5.4f, 0.f, 9.3f },                                                     // 北東の建物の中
		{ -2.9f, 0.f, -9.7f },                                                   // 南の路地
	};
	// 落ちている道具 : 石は開始の塔の上（目の前の木箱）と路地の隅、ほかは屋根の上と外周
	add_first_stones( l, -6.2f, lookout_height, 4.35f );
	for ( const Point& p : { Point{ 11.9f, 0.f, 3.9f }, Point{ -11.9f, 0.f, 4.6f }, Point{ 4.4f, 0.f, -11.9f }, Point{ -5.f, 0.f, 12.f } } ) { l.pickups.push_back( { p, Pickup::Kind::Stone } ); }
	l.pickups.push_back( { { 9.7f, 4.3f, 4.8f }, Pickup::Kind::Firework } );      // 北東の屋根
	l.pickups.push_back( { { 3.8f, 3.5f, -6.4f }, Pickup::Kind::Smoke } );        // 南の屋根
	l.pickups.push_back( { { 9.6f, 4.3f, -9.6f }, Pickup::Kind::Umbrella } );     // 南東の屋根
	l.pickups.push_back( { { -11.9f, 0.f, -4.f }, Pickup::Kind::Smoke } );        // 西の環
	l.pickups.push_back( { { 11.9f, 0.f, -11.9f }, Pickup::Kind::Firework } );    // 南東の隅

	// 窓辺の棚に置いた鉢 : 壁に寄って歩くと当たる。しゃがめば、棚の下を通れる
	auto sill = [&] ( const Rect& r, float fall_x, float fall_z )
	{
		constexpr float top = 1.02f;
		l.blocks.push_back( { r, top - 0.06f, top, Paint::Iron, false, false } );
		l.pots.push_back( { { ( r.min_x + r.max_x ) * 0.5f + fall_x * 0.02f, top, ( r.min_z + r.max_z ) * 0.5f + fall_z * 0.02f }, fall_x, fall_z } );
	};
	sill( { 0.97f, 8.35f, 1.3f, 8.95f },     1.f, 0.f );     // 北の路地
	sill( { 3.2f, 9.75f, 3.53f, 10.35f },   -1.f, 0.f );     // 北の路地の出口（向かいの壁）
	sill( { 5.2f, 0.3f, 5.53f, 0.9f },      -1.f, 0.f );     // 内の環の東
	sill( { 8.9f, -3.53f, 9.5f, -3.2f },     0.f, 1.f );     // 東の路地
	sill( { 1.6f, -10.8f, 2.2f, -10.47f },   0.f, -1.f );    // 南の環
	// 屋根の縁 : 縁から飛び降りると引っかける
	l.pots.push_back( { { -0.7f, 3.f, 5.7f }, 0.f, -1.f } );         // 開始の屋根の、板のたもと
	l.pots.push_back( { { 2.75f, center_rim_height, 1.6f }, 1.f, 0.f } );    // 中央の建物の低いふち

	// --- 屋根の見張り。北東の屋根の端を往復し、天井の穴を見る時間と、東の門・南の屋根を見る時間が入れ替わる ---
	EnemyPlan sentry;
	sentry.area = { 5.9f, -0.6f, 10.1f, 10.1f };
	sentry.posts = {
		{ { 6.1f, 4.3f, 4.8f },  -1.80f, 6.f },
		{ { 6.1f, 4.3f, -0.4f }, -2.36f, 0.f },
		{ { 9.9f, 4.3f, -0.4f },  3.14f, 6.f },
		{ { 6.1f, 4.3f, -0.4f }, -2.36f, 0.f },
	};

	// --- 道の要所（建物の入口は add_building が足している） ---
	l.passages.push_back( { 1.f, 5.5f, 3.5f, 10.5f } );        // 北の路地
	l.passages.push_back( { 5.5f, -3.5f, 10.5f, -1.f } );      // 東の路地
	l.passages.push_back( { -3.5f, -10.5f, -1.f, -5.5f } );    // 南の路地
	l.passages.push_back( { -10.5f, 1.f, -5.5f, 3.5f } );      // 西の路地
	l.passages.push_back( { -6.f, -4.f, -5.5f, -2.f } );       // 中庭への入口（内の環の側）
	l.passages.push_back( { -10.5f, -5.2f, -10.1f, -3.5f } ); // 中庭への入口（外の環の側）

	// 路地の巡回 : 中央の建物の 2 つの入口の前で立ち止まり、中を確かめる
	const std::vector< Point > patrol = { { 4.25f, 0.f, -4.25f }, { 4.25f, 0.f, 4.25f }, { 0.f, 0.f, 4.25f }, { -4.25f, 0.f, 4.25f }, { -4.25f, 0.f, -4.25f }, { 0.f, 0.f, -4.25f } };

	l.enemies = { { patrol }, sentry };    // 見る所が違うので、2 体とも見ていない時間ができる

	l.lookouts = patrol;
	for ( const float a : { -11.6f, -6.f, 0.f, 6.f, 11.6f } )
	{
		l.lookouts.push_back( { a, 0.f, 11.6f } );
		l.lookouts.push_back( { a, 0.f, -11.6f } );
		l.lookouts.push_back( { 11.6f, 0.f, a } );
		l.lookouts.push_back( { -11.6f, 0.f, a } );
	}
	for ( const Point p : { Point{ 2.25f, 0.f, 8.f }, Point{ 8.f, 0.f, -2.25f }, Point{ -2.25f, 0.f, -8.f }, Point{ -8.f, 0.f, 2.25f } } ) { l.lookouts.push_back( p ); }

	l.lookouts.push_back( { -9.2f, 0.f, -7.f } );    // 中庭
	l.lookouts.push_back( { 7.f, 0.f, 8.f } );       // 北東の建物の中

	// 敵が屋根へ上がる道 : 路地の敵は外階段から、屋根の見張りは板から、最後に見た所まで来る
	l.climbs = {
		{ { 10.95f, 0.f, -11.1f }, { 9.8f, 4.3f, -4.3f }, Climb::Kind::Walk, Point{ 10.95f, 4.3f, -3.85f } },    // 東の外階段（最上段から、屋根へ折れる）
		{ { -0.75f, 0.f, -4.95f }, { 4.8f, 3.5f, -6.3f }, Climb::Kind::Walk, Point{ 5.3f, 3.5f, -5.1f } },       // 南の外階段
		{ { 3.8f, 3.5f, -7.7f },   { 6.3f, 4.3f, -7.7f } },     // 南の屋根の踏み台
		{ { -1.6f, 3.f, 6.2f },    { -1.6f, 4.3f, 2.2f } },     // 開始の屋根 → 中央の屋根
		{ { 0.3f, 3.f, 9.2f },     { 4.2f, 4.3f, 9.2f } },      // 開始の屋根 → 北東の屋根
		{ { -0.3f, 3.5f, -7.f },   { -4.2f, 4.6f, -7.f } },     // 南の屋根 → 南西の屋根

		// 跳び移る : すき間は 2.5m。これで、どちらの敵も、すべての屋根と地面を行き来できる
		{ { 9.3f, 4.3f, -4.2f },   { 9.3f, 4.3f, -0.3f },  Climb::Kind::Jump },    // 南東の屋根 ⇔ 北東の屋根
		{ { 0.9f, 4.3f, 2.f },     { 6.2f, 4.3f, 1.8f },   Climb::Kind::Jump },    // 中央の屋根 ⇔ 北東の屋根
		{ { -2.4f, 4.3f, 2.f },    { -6.3f, 4.6f, 0.4f },  Climb::Kind::Jump },    // 中央の屋根 ⇔ 南西の北側の屋根

		// 飛び降りる
		{ { -11.8f, 0.f, 6.5f },   { -9.8f, 3.f, 6.5f },    Climb::Kind::Drop },    // 開始の屋根 → 西の環
		{ { -4.5f, 0.f, 4.2f },    { -4.5f, 3.f, 6.2f },    Climb::Kind::Drop },    // 開始の屋根 → 内の環
		{ { 0.6f, 0.f, -4.2f },    { 0.6f, 4.3f, -1.2f },   Climb::Kind::Drop },    // 中央の屋根 → 南の入口の前
		{ { 11.8f, 0.f, 3.f },     { 9.8f, 4.3f, 3.f },     Climb::Kind::Drop },    // 北東の屋根 → 東の環
		{ { 6.2f, 0.f, -2.3f },    { 6.2f, 4.3f, -4.2f },   Climb::Kind::Drop },    // 南東の屋根 → 東の路地
		{ { 2.2f, 0.f, -11.6f },   { 2.2f, 3.5f, -9.8f },   Climb::Kind::Drop },    // 南の屋根 → 南の環
		{ { -2.3f, 0.f, -9.9f },   { -4.3f, 4.6f, -9.9f },  Climb::Kind::Drop },    // 南西の屋根 → 南の路地
		{ { -11.6f, 0.f, 0.9f },   { -9.88f, 4.6f, 0.2f },  Climb::Kind::Drop },    // 南西の北側の屋根 → 西の環
	};
	l.roof_lookouts = {
		{ -9.2f, 3.f, 4.8f }, { -9.6f, 3.f, 9.4f }, { -3.f, 3.f, 9.5f }, { -1.5f, 3.f, 6.4f },    // 開始の屋根
		{ 0.6f, 4.3f, 2.1f }, { 0.6f, 4.3f, -1.2f },                                            // 中央の屋根
		{ 6.4f, 4.3f, 0.2f }, { 9.7f, 4.3f, 4.8f }, { 5.f, 4.3f, 9.6f },                        // 北東の屋根
		{ 0.4f, 3.5f, -9.6f }, { 3.8f, 3.5f, -6.4f },                                           // 南の屋根
		{ 9.6f, 4.3f, -9.6f }, { 6.4f, 4.3f, -4.4f },                                           // 南東の屋根
		{ -4.6f, 4.6f, -6.3f }, { -4.8f, 4.6f, -9.f },                                          // 南西の屋根
	};

	l.spawn = { -7.35f, lookout_height + 0.1f, 5.5f };    // 塔の屋上の角。目の前に、石の載った木箱が見える
	l.spawn_yaw = 2.36f;    // 中央（赤い塔）を向く（+z から +x へ 135 度）
	l.spawn_pitch = 0.6f;    // 見下ろす

	return l;
}

} // namespace blue_sky::chase_stage
