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
	WallTrim,   ///< 外壁の柱型と帯
	OutsideWarm, OutsideCool, OutsidePale,    ///< 外壁の向こうの町（中の区画と見分けられる、くすんだ色）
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

/// 触れると音が鳴る植木鉢や瓶。窓辺の棚や屋根の縁に置く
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
	std::vector< Pot > bottles;         ///< 石や缶を当てると割れる瓶。手の届かない棚に並べ、割れる音で敵の目をそらさせる
	std::vector< Block > obstacles;     ///< blocks のうち、陰にはなるが中へは入れない障害物（数えるため）
	std::vector< Pickup > pickups;      ///< 落ちている道具
	std::vector< Prop > props;          ///< 置いてあるだけの物
	std::vector< Beam > iron_floors;    ///< 鉄の橋（足音が変わる）

	Rect crawl_hole{};                  ///< しゃがまないと通れない穴（敵は通れない）
	std::vector< Rect > low_walls;      ///< しゃがむと隠れられる低い壁

	std::vector< EnemyPlan > enemies;
	std::vector< Beam > beams;
	std::vector< Light > lights;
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

} // namespace detail

/// 26m 四方のステージの配置を組み立てる
Layout make_layout();

} // namespace blue_sky::chase_stage
