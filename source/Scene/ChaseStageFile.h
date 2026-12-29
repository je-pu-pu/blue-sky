#pragma once

#include "ChaseStageLayout.h"

#include <cstdint>
#include <string>

/**
 * 追いかけっこのステージのファイル（media/chase/large.toml）の中身。書き方は doc/追いかけっこのステージの書き方.md
 *
 * ここにあるのは「何をどこに置くか」だけ。置いた物を箱や道にするのは ChaseStageLayoutLarge.h
 */
namespace blue_sky::chase_stage
{

struct StageFile
{
	/// 建物を通り抜ける、天井のある道。floor : 何階か（0 が地面）
	struct Hall { int floor = 0; bool along_x = true; float offset = 0.f; };

	/// 地面から 1 階の屋根へ上がる外階段
	struct Stairs { detail::Side side = detail::Side::North; float shift = 0.2f; };

	/// 7 × 7 の区画に建てる建物
	struct Building
	{
		int cell_x = 0, cell_z = 0;
		bool along_x = true;                     ///< 段の並ぶ向き
		std::vector< int > levels;               ///< 屋根の階。段のある建物は、西から東・南から北の順に 2〜3 個
		Paint paint = Paint::SouthWest;
		Skin skin = Skin::Facade;
		std::vector< Hall > halls;
		std::optional< Stairs > stairs;
		std::optional< detail::Side > court;     ///< 中庭のある建物なら、横の通り道の向き（東か西）
	};

	/// 広場の角の、7m 四方の小さい建物
	struct Kiosk { float x = 0.f, z = 0.f; int level = 1; Paint paint = Paint::SouthWest; detail::Side stairs = detail::Side::North; };

	/// 路地に渡す橋。alley : 小さい方の区画の番号（1 なら、1 と 2 の間の路地）
	struct Bridge { bool along_x = true; int alley = 0; float at = 0.f; int level = 1; };

	struct Patrol { RobotKind kind = RobotKind::Gunner; int floor = 0; std::vector< std::pair< float, float > > points; };

	/// 向きを変えながら立つ所。yaw と view は度（0 が北、90 が東）
	struct Watch { float x = 0.f, z = 0.f, yaw = 0.f, stay = 5.f; };
	struct Sentry { int cell_x = 0, cell_z = 0, level = 1; std::vector< Watch > posts; };
	struct Gatekeeper { float x = 0.f, z = 0.f; int floor = 0; float view = 45.f; std::vector< std::pair< float, float > > looks; };

	/// 壁に付ける物。x・z は壁の面の上の点、facing は壁の向き
	struct WallBell { float x = 0.f, z = 0.f, y = 0.f; detail::Side facing = detail::Side::North; };
	struct BottleShelf { float x = 0.f, z = 0.f, y = 0.f; detail::Side facing = detail::Side::North; int count = 3; };

	struct Slide { float from_x = 0.f, from_z = 0.f, to_x = 0.f, to_z = 0.f; int from_floor = 0, to_floor = 0; };

	/// 壁ぎわに置く隠れ場所。facing は出入りする向き
	struct HidingPlace { HideoutKind kind = HideoutKind::Bin; float x = 0.f, z = 0.f; int floor = 0; detail::Side facing = detail::Side::North; float width = 1.f; };

	enum class ObstacleKind { Crates, Concrete, Bricks, Units };
	struct Obstacle { ObstacleKind kind = ObstacleKind::Crates; float x = 0.f, z = 0.f, size_x = 1.f, size_z = 1.f; int floor = 0; };

	enum class BoxKind { Crate, LowWall, Chimney, Unit };
	struct Box { BoxKind kind = BoxKind::Crate; float x = 0.f, z = 0.f, size_x = 1.f, size_z = 1.f; int floor = 0; };

	struct Stall { float x = 0.f, z = 0.f; bool along_x = true; Skin cloth = Skin::ClothRed; };
	struct Spot { float x = 0.f, z = 0.f; int floor = 0; };
	struct WindowPot { float x = 0.f, z = 0.f; detail::Side facing = detail::Side::North; };
	struct Item { Pickup::Kind kind = Pickup::Kind::Stone; float x = 0.f, z = 0.f; int floor = 0; };

	/// ひとまとまりの、町の物（高さは階でなく m）
	struct Group
	{
		std::string name;
		std::vector< Block > blocks;
		std::vector< Rail > strips;      ///< 骨と、骨に張った布
		std::vector< Prop > props;
		std::vector< Light > lights;
		std::vector< Pickup > pickups;
	};

	float gate_time = 25.f;              ///< 警報で門が閉まっている時間 (s)
	float alarm_radius = 34.f;           ///< 警報や声が、ほかの敵に届く距離 (m)
	std::uint32_t decoration_seed = 1;   ///< 飾り（壁の室外機・洗濯物）の散らばり方
	float north_gate = 0.f, east_gate = 0.f, west_gate = 0.f;    ///< 門の真ん中（北は x、東と西は z）

	std::vector< Building > buildings;
	std::vector< Kiosk > kiosks;
	std::vector< Bridge > bridges;
	std::vector< Patrol > patrols;
	std::vector< Sentry > sentries;
	std::vector< Gatekeeper > gatekeepers;
	std::vector< WallBell > bells;
	std::vector< BottleShelf > bottle_shelves;
	std::vector< Slide > ziplines;
	std::vector< Rect > noisy_floors, floor_switches;
	std::vector< HidingPlace > hideouts;
	std::vector< Obstacle > obstacles;
	std::vector< Box > boxes;
	std::vector< Stall > stalls;
	std::vector< Spot > cans;
	std::vector< WindowPot > pots;
	std::vector< Item > pickups;
	std::vector< Group > groups;

	/// 読み飛ばした所（"ファイル:行: 理由"）
	std::vector< std::string > warnings;
};

/// 100m のステージのファイル（作業フォルダーは source）
constexpr const char* LARGE_STAGE_FILE = "media/chase/large.toml";

/**
 * 文字列から読む。書き間違えた項目は、理由を warnings に残して、その 1 行だけ飛ばす
 *
 * @throw common::exception 文法の誤り・読めない版（ステージを始められない）
 */
StageFile parse_stage_file( const std::string& text, const std::string& file_name );

/// ファイルから読む。@throw common::exception ファイルが無い・文法の誤り・読めない版
StageFile load_stage_file( const std::string& file_name );

} // namespace blue_sky::chase_stage
