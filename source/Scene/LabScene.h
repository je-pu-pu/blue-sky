#pragma once

#include "Scene.h"

#include <blue_sky/ecs/component/VertexListComponent.h>

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace sol { class state; }

namespace core::ecs
{
	class CameraComponent;
	class TransformComponent;
}

namespace blue_sky
{
	class ClonedResources;
	class LabObject;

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

	/// ペン（ペンタブレットかマウス）の状態
	struct Pen
	{
		Vector position;			///< 描く面の上の位置
		float_t pressure = 0.f;		///< 押す強さ（0 : 離している 〜 1）
		bool is_eraser = false;		///< 消す側か
		float_t azimuth = 0.f;		///< ペンの傾く向き
		float_t altitude = 0.f;		///< ペンの立て具合
	};

	/// 見る位置（中心の周りを回る）
	struct Orbit
	{
		Vector center = Vector( 0.f, 0.f, 0.f );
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
	string_t							text_;						///< 画面の左下に出す文字

	core::ecs::TransformComponent*		camera_transform_ = nullptr;
	core::ecs::CameraComponent*			camera_component_ = nullptr;
	Orbit								orbit_;
	bool								is_view_kept_ = false;		///< 読み直しなので、見る位置を変えない
	Color								background_;
	bool								is_left_drag_used_ = false;	///< 左ドラッグを表現が使う（見る位置は右ドラッグだけで回す）

	bool								is_window_visible_ = true;	///< 一覧と調整の窓（F7）

	string_t make_file_stamp() const;
	void find_entries();
	void load_shaders();
	string_t shorten_path( string_t ) const;
	void open( const string_t& folder );
	void bind( sol::state& );
	void clear_objects();
	void watch_files();

	core::ecs::EntityId add_model( const string_t& model_name, const Vector& position );
	core::ecs::EntityId add_vertex_list( const ecs::VertexListComponent::Layout& );
	LabObject make_object( core::ecs::EntityId );

	std::vector< string_t > find_model_names() const;
	std::vector< string_t > find_model_shader_names() const;
	Pen get_pen( float_t depth ) const;
	Vector get_pen_plane_center( float_t depth ) const;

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
