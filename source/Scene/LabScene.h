#pragma once

#include "Scene.h"

#include <filesystem>
#include <memory>
#include <vector>

namespace core::ecs
{
	class TransformComponent;
}

namespace blue_sky
{
	class ClonedResources;

namespace lab
{
	class LabScript;
}

/**
 * 表現の実験室
 *
 * media/lab の中のフォルダー 1 つが、表現 1 つ（main.lua とシェーダー .fx）。フォルダーを足すだけで一覧に出る。
 * ファイルを保存すると、動かしたまま反映する。書き間違えても落とさず、理由を画面に出して、直るのを待つ。
 * 書き方は doc/表現の実験室.md。
 *
 * ステージ名（BLUE_SKY_START_STAGE）が表現のフォルダーの名前なら、それから始める
 */
class LabScene : public Scene
{
public:
	static inline const char_t* name = "lab";

private:
	/// 一覧に出す表現 1 つ
	struct Entry
	{
		string_t folder;	///< フォルダーの名前
		string_t title;		///< 一覧に出す名前（main.lua の title。無ければフォルダーの名前）
	};

	/// 物の近くに出す名前
	struct Label
	{
		core::ecs::EntityId entity_id;
		string_t text;
	};

	/// 見る位置（原点の周りを回る）
	struct Orbit
	{
		float_t distance = 4.f;
		float_t yaw = 0.f;		///< 横（度）
		float_t pitch = 10.f;	///< 見下ろす角度（度）
	};

	std::filesystem::path	directory_;				///< 表現を置くフォルダー
	std::vector< Entry >	entries_;
	string_t				current_;				///< 今の表現のフォルダーの名前
	string_t				shader_error_;			///< 読めなかったシェーダーの理由
	string_t				file_stamp_;			///< 見張っているファイルの印（変わったら読み直す）
	float_t					watch_wait_ = 0.f;		///< 次に調べるまでの時間

	std::unique_ptr< lab::LabScript >	script_;
	std::unique_ptr< ClonedResources >	resources_;	///< 今の表現が作ったモデルとシェーダー
	std::vector< core::ecs::EntityId >	objects_;	///< 今の表現が作った物
	std::vector< Label >				labels_;

	core::ecs::TransformComponent*		camera_transform_ = nullptr;
	Orbit								orbit_;
	bool								is_view_kept_ = false;		///< 読み直しなので、見る位置を変えない
	Color								background_;

	bool								is_window_visible_ = true;	///< 一覧と調整の窓（F7）

	string_t make_file_stamp() const;
	void find_entries();
	void load_shaders();
	string_t shorten_path( string_t ) const;
	void open( const string_t& folder );
	void clear_objects();
	void watch_files();

	core::ecs::EntityId add_model( const string_t& model_name, const Vector& position );

	void update_camera();
	void render_window();
	void render_labels();

	string_t get_error() const;

public:
	explicit LabScene( GameMain& game_main );
	~LabScene() override;

	void update() override;
	void render() override;

	void on_function_key_down( int ) override;

	bool is_clip_cursor_required() override { return false; }
};

} // namespace blue_sky
