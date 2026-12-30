#pragma once

#include <blue_sky/type.h>
#include <Scene/SceneRequest.h>

#include <functional>
#include <optional>
#include <vector>

namespace blue_sky::dev
{

/**
 * 開発用の環境変数の値（GameMain が起動時に 1 回だけ読む）
 *
 * 以前は GameMain の各所（コンストラクタ・setup_scene・フレームの保存など）がその場で環境変数を読んでいた。
 * 名前と意味は変えていない。どれも設定しなければ何もしない。
 * シーンが読む開発用の環境変数（BLUE_SKY_DEBUG_DUMP_STAGE など）はシーンのもので、ここには入れない
 */
struct DevOptions
{
	/// 環境変数を読む関数（無ければ nullopt。値が空でも設定されていれば空の文字列）。テストでは偽物を渡す
	using GetEnvironment = std::function< std::optional< string_t >( const char_t* name ) >;

	std::optional< string_t >	start_scene;				///< BLUE_SKY_START_SCENE : 起動時のシーン（設定 debug.start_scene より優先）
	std::optional< string_t >	start_stage;				///< BLUE_SKY_START_STAGE : 起動時のステージ（game_play はステージ名が要る）
	std::optional< string_t >	style;						///< BLUE_SKY_STYLE : 本編に最初から掛ける手描き風の表現（pencil・ink・watercolor。F6 で切り替え）
	std::optional< string_t >	start_overlay;				///< BLUE_SKY_START_OVERLAY : 起動時に開くオーバーレイ（設定 debug.start_overlay より優先。"options?tab=controls" のように引数も付けられる）

	std::vector< int >			capture_frames;				///< BLUE_SKY_CAPTURE_FRAMES="60,120" : 描画結果を PNG に保存するフレーム
	string_t					capture_directory = "dump";	///< BLUE_SKY_CAPTURE_DIR : 保存先（既定 dump）
	bool						capture_glyph_atlas = false;	///< BLUE_SKY_CAPTURE_GLYPH_ATLAS : 文字のアトラスも保存する

	int							display_change_width = 0;	///< BLUE_SKY_DEBUG_DISPLAY_CHANGE="幅x高さ" : 120 フレーム目に解像度を変えて適用する（0 なら変えない）
	int							display_change_height = 0;

	unsigned long				fixed_step_msec = 0;		///< BLUE_SKY_DEBUG_FIXED_STEP_MSEC : 1 フレームの経過時間をいつもこの値にする（0 なら本当の時間）

	bool						is_low_power_gpu = false;	///< BLUE_SKY_DEBUG_GPU="low" : 省電力の GPU（CPU 内蔵など）で描く（弱い GPU での速さを確かめるため）

	bool						is_sun_shadow_enabled = true;	///< BLUE_SKY_DEBUG_SHADOW="off" : 追いかけっこの太陽の影を描かない（影の時間を測るため）

	bool						is_direct_3d_debug_enabled = true;	///< BLUE_SKY_DEBUG_D3D="off" : Debug 版で、Direct3D の検査機能を使わない（遊ぶための起動。描く命令の数だけ速くなる）

	int							frame_time_first = 0;		///< BLUE_SKY_DEBUG_FRAME_TIME="最初,最後" : フレームの時間を測る範囲（0 なら測らない）
	int							frame_time_last = 0;

	float_t						camera_walk_distance = 0.f;	///< BLUE_SKY_DEBUG_CAMERA_WALK="距離,秒[,下を向く角度]" : 本編のカメラだけを、前へ歩いて戻り、左右を見回す動きにする（1 周の秒数。秒が 0 なら動かさない）
	float_t						camera_walk_pitch = 0.f;	///< 同上。下を向く角度（度。省略すれば 0）
	float_t						camera_walk_seconds = 0.f;

	/// 立つ場所 (m) と向き（度）
	struct Viewpoint { float_t x = 0.f, y = 0.f, z = 0.f, yaw = 0.f, pitch = 0.f; };
	std::optional< Viewpoint >	start_viewpoint;			///< BLUE_SKY_DEBUG_START_VIEW="x,y,z,向き,下を向く角度" : 追いかけっこを始める場所と向き（いつも同じ所の絵を撮るため）

	string_t					lab_directory = "media/lab";	///< BLUE_SKY_LAB_DIRECTORY : 表現の実験室が読むフォルダー（遊ぶための写しから、元のファイルを見張るため）

	std::vector< SceneRequest >	scene_sequence;				///< BLUE_SKY_DEBUG_SCENE_SEQUENCE="stage_select,game_play:1-1,title" : 順に置き換えるベースシーン

	/// 環境変数を読んで値を作る（読めない・形の違う値は、設定しなかったのと同じにする）
	static DevOptions read( const GetEnvironment& get_environment );

	/// このプロセスの環境変数から読む
	static DevOptions read_from_environment();
};

/// このプロセスの環境変数を読む（無ければ nullopt）
std::optional< string_t > get_environment_variable( const char_t* name );

} // namespace blue_sky::dev
