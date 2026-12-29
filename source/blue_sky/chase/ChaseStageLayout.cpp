#include "ChaseStageLayoutParts.h"

namespace blue_sky::chase_stage
{

Layout make_layout()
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
