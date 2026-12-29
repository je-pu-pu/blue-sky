#pragma once

#include <blue_sky/ecs/component/PatrolComponent.h>

#include "Scene.h"
#include "ChaseStageLayout.h"
#include <random>
#include <core/math/Vector.h>
#include <core/nav/NavMesh.h>
#include <core/graphics/Model.h>
#include <core/graphics/Shader.h>
#include <memory>
#include "ChaseBurst.h"
#include "ChaseRun.h"

#include <optional>
#include <functional>
#include <vector>

namespace core::ecs
{
	class Entity;
	using EntityId = unsigned int;
	class TransformComponent;
	class CameraComponent;
}

namespace blue_sky::ecs
{
	class ParticleEffectSystem;
	struct FpsPlayerComponent;
}

namespace blue_sky
{

/**
 * 敵AI（知覚・警戒・パトロール）の縦スライス検証シーン。
 *
 * 地面＋遮蔽ビル＋ウェイポイントを巡回する敵を配置し、FPS プレイヤー（＝侵入者）が
 * 視界錐に入ると 無警戒→不審→捜索→警報 と警戒が上がる様子を可視化する。
 * 視界錐・パトロール経路・最終視認地点を Bullet デバッグ線で描画する。
 */
class EnemyAiTestScene : public Scene
{
public:
	static inline const char_t* name = "enemy_ai_test";

	/// ステージ形状。機構（AI・戦闘・動詞）は共通で、地形/敵/目標の配置だけを切り替える。
	enum class StageKind
	{
		Compact,  ///< 従来の検証用の小さな街（enemy_ai_test）
		Large,    ///< 広くて高低差の大きい街（enemy_ai_test_large）。縦の動詞をテストする
		Chase,    ///< 路地の密な小さい区画で「盗んで逃げる」（enemy_ai_test_chase）。追いかけっこだけをテストする
	};

	explicit EnemyAiTestScene( GameMain& game_main, StageKind kind = StageKind::Compact );
	~EnemyAiTestScene() override;

	void update() override;
	void render() override;

	bool is_clip_cursor_required() override { return true; }

private:
	/// 敵の種別（doc/動詞とゲームシステム.md 4章）。滞空タイプ（飛行ドローン）はまだ無い。
	enum class EnemyKind
	{
		Ground,   ///< 地上の歩行ロボ。上をほとんど見ない ＝「高いほど安全」を保証する側
		AntiAir,  ///< 対空。地上に居たまま上方を広く見る ＝ 空の「下」からの脅威
	};

	void spawn_enemy( const core::math::Vector& start, const std::vector< core::math::Vector >& waypoints, EnemyKind kind = EnemyKind::Ground );
	void draw_debug();

	void build_stage_compact();  ///< 従来の小さな街を組む（地形・敵・目標）
	void build_stage_large();    ///< 広くて高低差の大きい街を組む（縦の動詞テスト用）
	void build_stage_chase();    ///< 追いかけっこの区画を組む（配置は ChaseStageLayout.h）

	StageKind stage_kind_ = StageKind::Compact;

	float nav_ground_half_ = 25.f; ///< navmesh の地面矩形の半径（ステージの広さに合わせる）

	core::ecs::Entity* player_ = nullptr;
	core::ecs::TransformComponent* player_transform_ = nullptr;
	core::ecs::CameraComponent* player_camera_ = nullptr;
	blue_sky::ecs::FpsPlayerComponent* fps_player_ = nullptr;

	std::vector< core::ecs::Entity* > enemies_;
	std::vector< EnemyKind >          enemy_kinds_;   ///< 各敵の種別（enemies_ と同順）

	core::math::Vector player_spawn_;   ///< プレイヤーの初期位置（捕捉時に戻す先）
	float caught_flash_ = 0.f;          ///< 捕捉演出（"CAUGHT" 表示）の残り時間 (s)

	core::ecs::Entity* firework_ = nullptr; ///< 花火（陽動の音源）。使い回す（生成/破棄しない）
	float firework_timer_ = 0.f;            ///< 花火が発音している残り時間 (s)

	core::ecs::Entity* smoke_ = nullptr;    ///< 煙玉（視線を遮る球）。使い回す
	float smoke_timer_ = 0.f;               ///< 煙が有効な残り時間 (s)
	std::optional< core::ecs::EntityId > smoke_effect_;    ///< 出ている煙の見た目（追いかけっこだけ）
	blue_sky::ecs::ParticleEffectSystem* particle_effects_ = nullptr;    ///< 煙などの粒子の効果。持ち主は EntityManager

	/// 障害物ビル（接地した直方体）。center はワールド中心、half は半径。
	struct Obstacle { core::math::Vector center; core::math::Vector half; };

	std::unique_ptr< core::nav::NavMesh > navmesh_;              ///< パトロール/追跡用 navmesh
	std::vector< Obstacle >           obstacles_;               ///< 建物（障害物）。描画・当たり・navmesh の穴に使う
	std::vector< core::math::Vector > nav_edges_;               ///< navmesh のポリゴン辺（描画用キャッシュ）
	std::vector< blue_sky::ecs::PatrolComponent::Crossing > enemy_crossings_;    ///< nav_links_ の渡り方（歩く・跳ぶ）
	std::vector< core::nav::OffMeshLink > nav_links_;           ///< オフメッシュ接続（地上↔屋上。描画用）

	/// 直方体を1つ生成する（描画スケール＋静的コリジョン）。
	/// is_solid が false なら見た目だけ（当たりを付けない）。
	/// texture_path を渡すと lit シェーダ＋そのテクスチャ（ビル外壁など）、null なら単色。
	core::ecs::Entity* spawn_solid_box( const core::math::Vector& center, const core::math::Vector& half, const core::Color& color, const char_t* texture_path = nullptr, bool is_solid = true );

	/// 階段を作る（low→high の段状ボックス＝見た目/当たり ＋ オフメッシュ接続）。
	/// 水平移動は x/z の大きい方の軸に沿う（軸並行）。敵はリンクを 3D で渡って昇降する。
	void add_stairs( const core::math::Vector& low, const core::math::Vector& high, float width, const core::Color& color );

	/// 橋を作る（a→b の水平スラブ＝見た目/当たり ＋ オフメッシュ接続）。a.y と b.y は同じ高さ。
	void add_bridge( const core::math::Vector& a, const core::math::Vector& b, float width, const core::Color& color );

	void build_navmesh();               ///< 地面＋建物＋コネクタ(nav_links_)から navmesh を焼く

	core::ecs::Entity* carried_ = nullptr;  ///< 運搬中の死体（ダウン敵）。null なら運搬なし

	// 色・外壁違いの箱のために複製したモデルとシェーダー（シーンを壊すときに解放する）
	std::vector< core::graphics::ModelHandle >  cloned_models_;
	std::vector< core::graphics::ShaderHandle > cloned_shaders_;
	void remember_clone( core::graphics::Model* model, core::graphics::Shader* shader );

	void check_caught();                ///< 警戒中の敵に接近されたらスポーンへ戻す
	void teleport_player( const core::math::Vector& feet ); ///< プレイヤーを剛体ごと足元 feet へ瞬間移動する（速度は消す）

	// --- 発見後の脅威・戦闘（プレイヤー HP・敵の射撃） ---
	float player_hp_          = 100.f;  ///< プレイヤーの体力
	float player_hp_max_      = 100.f;
	float combat_fire_interval_ = 0.7f; ///< 敵の発砲間隔 (s)
	float combat_shot_damage_ = 14.f;   ///< 1発の被ダメージ
	float combat_regen_       = 8.f;    ///< 見られていない時の回復 (/s)
	float hit_flash_          = 0.f;    ///< 被弾演出の残り (s)
	std::vector< float >              enemy_fire_cd_;  ///< 各敵の発砲クールダウン（enemies_ と同順）
	std::vector< core::math::Vector > combat_tracers_; ///< 狙ってくる敵の目の位置（レーザー線描画用）
	bool  any_alarmed_prev_ = false;    ///< 前フレームに Alarmed の敵がいたか（発見スティングの立ち上がり検出）
	void  respawn_player();             ///< やられた : スポーンへ戻す＋HP/警戒/スコアをリセットし、音と演出を出す
	void  reset_run();                  ///< スポーンへ戻す＋HP/警戒/道具をリセット（音と演出は出さない）
	void  update_combat();              ///< 視認中の Alarmed 敵が一定間隔で射撃、HP 0 でやられ

	// --- 縦軸のコスト（落下ダメージ）と「降りる」動詞（傘） ---
	// 高さに代償が無いと「飛ぶ＝有限資源で一時的な自由を買う」（doc/動詞とゲームシステム.md 2章）が
	// 成立しない。落下ダメージがジェット燃料に意味を与え、傘がその出口になる。
	float fall_safe_speed_   = 8.f;     ///< この着地速度までは無傷 (m/s ≒ 3.3m 落下)
	float fall_lethal_speed_ = 17.f;    ///< この着地速度で満タンから即死 (m/s ≒ 15m 落下)
	float fall_flash_        = 0.f;     ///< 落下ダメージ演出の残り (s)
	int   umbrella_count_    = 3;       ///< 傘の所持数（空中で開くたびに 1 消費）
	int   umbrella_start_    = 3;       ///< 開始時／やり直し時の所持数
	int   umbrella_max_      = 5;       ///< 所持上限（拾い物で補給）
	void  update_umbrella();            ///< 傘の開閉入力と所持数を処理
	void  update_fall_damage();         ///< 着地衝撃 (landing_impact) を HP ダメージへ変換

	/// 事前ロード済みの 3D 音を、ワールド座標を与えてワンショット再生（方向＋距離）。
	void play_sound_3d( const char* sound_name, const core::math::Vector& pos );

	// --- 3D サウンド確認用ビーコン: 自分の位置にループ音を落とし、離れて回ると左右/距離が分かる ---
	bool               beacon_on_ = false;
	core::math::Vector beacon_pos_;

	void update_firework();             ///< 花火の投擲入力と発音タイマを処理
	void update_smoke();                ///< 煙玉の投擲入力と有効タイマを処理
	void try_neutralize();              ///< 背後・近接の敵を無力化（ダウン）する

	// --- 目標収集ゲーム（要所の黄色い立方体を拾う→+1→次へ。連続30でクリア。捕まると 0） ---
	core::ecs::Entity* target_ = nullptr;               ///< 収集目標（黄色い小立方体）
	std::vector< core::math::Vector > target_points_;   ///< 目標の出現候補（要所の中心位置）
	std::size_t current_target_ = 0;                    ///< 現在の目標位置の添字
	int   score_ = 0;                                   ///< 連続獲得ポイント（捕まると 0）
	bool  cleared_ = false;                             ///< 連続30で true
	float target_spin_ = 0.f;                           ///< 目標の回転角（視認性）
	void  place_target();                               ///< 目標を現在の要所へ配置
	void  update_target();                              ///< 目標の回転・収集判定・次への移動

	// --- 盗んで逃げる（StageKind::Chase だけ）。品物には target_（黄色い立方体）を使う ---
	core::math::Vector item_position_;                  ///< 品物の中心
	bool  has_item_ = false;                            ///< 品物を持っているか
	std::vector< chase_stage::Trap > chase_layout_traps_;    ///< 仕掛けの場所
	bool  is_quiet_escape_ = false;                     ///< 前の回は、気づかれずに逃げ切ったか
	bool  is_alarm_raised_ = false;                     ///< この回で警報が鳴ったか（鳴ると仕掛けは切れる）
	float alarm_hold_timer_ = 0.f;                      ///< 警報に気づいた敵が立ち止まっている残り時間 (s)
	string_t alarm_cause_;                              ///< 何で気づかれたか（警報・敵に見つかった理由のうち新しい方）
	string_t caught_text_;                              ///< 捕まったときに出す文
	std::vector< core::ecs::Entity* > trap_marks_;      ///< 仕掛けの見た目
	std::vector< core::math::Vector > trap_mark_positions_;  ///< その底の中心（trap_marks_ と同順）
	// 敵の体。胴は敵の Entity 自身、ほかは飾り（当たりは無い）。毎フレーム update_chase_body が置き直す
	struct BodyPart { core::ecs::Entity* entity; core::math::Vector size; core::graphics::ShaderHandle shader; };
	core::ecs::Entity* spawn_surface_box( const core::math::Vector& center, const core::math::Vector& half, chase_stage::Paint paint, chase_stage::Skin skin, bool is_solid );
	core::Color surface_color_;                         ///< 最後に spawn_surface_box が使った色
	void build_chase_body( std::size_t index );
	void update_chase_body( std::size_t index );
	void draw_chase_bullet( std::size_t index ) const;
	void draw_chase_lamps( std::size_t index ) const;

	float hurt_timer_ = 0.f;                            ///< 撃たれてから、体力が戻りはじめるまでの残り時間 (s)
	float slow_timer_ = 0.f;                            ///< 撃たれて足が鈍っている残り時間 (s)
	float miss_flash_ = 0.f;                            ///< 外れた弾の線を出す残り時間 (s)
	bool  is_shot_down_ = false;                        ///< 撃たれて倒れたか（倒れた理由の文に使う）
	std::mt19937 shot_random_{ std::random_device{}() };
	float roof_noise_radius_ = 0.f;                     ///< 屋根の上で動いた音が届く水平の距離 (m)。0 なら音は無い
	std::size_t attacker_ = 0;                          ///< 最後に撃った・捕まえた敵（倒れたとき、そちらを向く）
	std::size_t focus_enemy_ = 0;                       ///< 働きかけられる敵（chase_focus_ が敵のとき）
	std::vector< chase_stage::Plank > chase_planks_;
	std::vector< chase_stage::Rect > noisy_floors_;
	std::vector< chase_stage::Rect > stairs_;
	std::vector< core::math::Vector > roof_lookouts_;
	std::vector< Obstacle > nav_roofs_;                 ///< 敵の歩ける面に足す屋根（下は通れるので、地面から立つ obstacles_ と分ける）
	float foot_distance_ = 0.f;                         ///< 自分の前の足音から進んだ距離 (m)
	int   foot_count_ = 0;
	float quiet_timer_ = 0.f;                           ///< どちらかの敵がしゃべっていて、もう 1 体の独り言を待たせる残り時間 (s)
	bool  is_on_plank_ = false;                         ///< 板の上にいるか（遅くなり、きしむ）
	float rise_limit_ = 0.f;                            ///< いま許す上向きの速さ (m/s)。屋根の縁に走って当たったとき、跳ね上がらないようにする
	float floor_step_ = 0.f;                            ///< 板・鉄板の上で、前の音から進んだ距離 (m)
	string_t noise_cause_;                              ///< いま出している音の、気づかれた理由の文
	chase_stage::Rect sentry_area_{};
	std::vector< chase_stage::Post > sentry_posts_;
	float escaped_timer_ = 0.f;                         ///< 「逃げ切った」の表示の残り時間 (s)
	float player_start_yaw_ = 0.f;                      ///< 開始・やり直しのときの向き
	float player_start_pitch_ = 0.f;                    ///< 開始・やり直しのときに見下ろす角度
	core::math::Vector player_prev_position_;           ///< 前のフレームのプレイヤーの位置（屋根の上で動いたか）

	std::vector< core::math::Vector > chase_lookouts_;     ///< 屋根の上を探すときに立つ所の候補
	std::vector< core::math::Vector > chase_patrol_;       ///< 盗む前の巡回（中央の建物の周り）
	std::vector< chase_stage::Hideout > chase_hideouts_;
	enum class HidePhase { None, Entering, Inside, Leaving };
	HidePhase hide_phase_ = HidePhase::None;
	std::size_t hideout_ = 0;                           ///< 入っている隠れ場所（hide_phase_ が None でないとき）
	float hide_timer_ = 0.f;                            ///< 出入りの残り時間 (s)
	bool  is_hide_seen_ = false;                        ///< 入る所を見られたか（敵が引き出しに来る）

	/// 敵ごとの、追いかけっこの音のための記録（enemies_ と同順）
	struct ChaseEnemy
	{
		core::math::Vector home;                        ///< やり直しで戻す位置
		core::math::Vector prev_position;
		float step_distance = 0.f;                      ///< 前の足音から進んだ距離 (m)
		int   prev_state = 0;                           ///< 前のフレームの警戒の状態（ai::AlertState）
		float search_time = 0.f;                        ///< 探し続けている時間 (s)
		float look_timer = 0.f;                         ///< 探す所に着いて、見回している時間 (s)
		std::vector< std::size_t > searched;            ///< もう見た所（chase_lookouts_ の添字）
		float empty_time = 0.f;                         ///< 品物の無い台を見ている時間 (s)
		float down_timer = 0.f;                         ///< 倒されてからの時間 (s)
		bool  is_body_found = false;                    ///< 倒れているのを、もう 1 体に気づかれた（気づくのは、倒れるたびに 1 回だけ）
		float since_detected = 100.f;                   ///< プレイヤーを最後に見た・聞いてからの時間 (s)
		core::math::Vector known_position;              ///< 最後に知ったプレイヤーの位置
		string_t cause;                                 ///< 最後に気づいた理由

		bool  is_sentry = false;                        ///< 屋根の見張りか（地上へは下りない）
		std::size_t post = 0;                           ///< 向かっている持ち場
		float post_timer = 0.f;                         ///< 持ち場に着いてからの時間 (s)

		float aim_timer = 0.f;                          ///< 狙い続けている時間 (s)。物陰に入られると 0 に戻る
		float shot_hold_timer = 0.f;                    ///< 撃った後、立ち止まっている残り時間 (s)。この間に隠れられる
		bool  is_aiming = false;                        ///< このフレーム、狙っているか
		float arm = 0.f;                                ///< 銃を持つ腕の上がり具合 (0 : 下げている / 1 : こちらを向ききった)
		float recoil = 0.f;                             ///< 撃った反動 (1 から 0 へ)
		float bullet_timer = 0.f;                       ///< 弾の筋を出す残り時間 (s)
		core::math::Vector bullet_from, bullet_to;
		core::math::Vector aim_point;                   ///< 狙っている所
		core::math::Vector muzzle;                      ///< 銃口の位置
		std::vector< BodyPart > parts;                  ///< 頭・目・左腕・右腕・銃・頭の灯・胸の灯 の順
		float body_clock = 0.f;
		string_t voice;                                 ///< 最後に言った言葉の音の名前
		float talk_timer = 6.f;                         ///< 次の独り言までの時間 (s)
		bool  was_chasing = false;                      ///< 気づいてから、追いかけたか（あきらめるときの言葉が変わる）
		int   talk_count = 0, step_count = 0;
		float fall_speed = 0.f;                         ///< 足場を失って落ちる速さ (m/s)
		float land_timer = 0.f;                         ///< 着地して、動けない残り時間 (s)
		bool  was_airborne = false;
		bool  is_shooting = false;                      ///< 弾が届くので、足を止めて撃つ（構える・撃つ・次を構えるまでの間）
		float lost_aim_time = 0.f;                      ///< 構えている途中で、相手が見えなくなってからの時間 (s)
		std::optional< core::math::Vector > climb_goal; ///< 相手が階段や板の途中にいるとき、そこを通り抜けるために向かう端
		core::math::Vector stall_position;              ///< 赤い（見つけて追っている）間に、進めずにいるかを測る起点
		float stall_time = 0.f;                         ///< 起点から離れられずにいる時間 (s)
		bool  is_stall_logged = false;
		float no_aim_timer = 0.f;                       ///< 撃てない角度だったので、構えずに動く残り時間 (s)
		int   burst_left = 0;                           ///< 連射で、まだ撃っていない数
		int   burst_hits = 0, burst_blind = 0;          ///< 今の連射で当たった数・相手が陰に入ってから撃った数
		float burst_timer = 0.f;                        ///< 次の弾までの時間 (s)
		bool  is_wall_hit = false;                      ///< 弾が壁や地面に当たった
		float react_timer = 0.f;                        ///< 気づいてから、構えはじめるまでの残り時間 (s)
		bool  has_arrived = false;                      ///< 最後に見た所に着いたか。着くまでは、あきらめない
		float approach_time = 0.f, stuck_time = 0.f;    ///< 向かっている時間・進めずにいる時間 (s)
		std::size_t peek = SIZE_MAX;                    ///< のぞきに行っている隠れ場所（無ければ SIZE_MAX）
		core::math::Vector reach_position;              ///< can_reach を調べた位置
		bool  is_reachable = false;                     ///< known_position まで歩いて行けるか
		float head_yaw = 0.f;                           ///< 首の向き（体に対して）
		float ready = 0.f;                              ///< 警戒して、銃を少し持ち上げている具合
		float lean = 0.f;                               ///< 前のめりの具合 (m)
		float walked = 0.f, walk_speed = 0.f;           ///< 腕の振り（歩いた長さ・速さの割合）
		float lamp_power[ 3 ] = {};                     ///< 灯の明るさ（目・頭・胸）
		core::math::Vector lamp_position[ 3 ];
		core::graphics::ShaderHandle shader;            ///< 体の色（警戒の状態で変える）
	};
	std::vector< ChaseEnemy > chase_enemies_;

	/// 敵ごとに別の音として読む（同じ名前だと、2 体目が鳴らしたときに 1 体目の音が切れる）
	static string_t get_enemy_sound( const char* name, std::size_t index ) { return string_t( name ) + "-" + std::to_string( index ); }
	void stop_enemy_sound( const char* name, std::size_t index );

	/// 敵の独り言（"found" など。tools/chase_assets/robot_voice.py の LINES）。前の言葉を止めて、敵の位置から言う
	void say( std::size_t index, const char* line );
	void update_enemy_voice( std::size_t index );       ///< 言葉の位置を敵に合わせ、状態に合わせた独り言を、間を空けて言う
	void load_chase_sounds();
	void play_footstep( float volume );
	void play_sound_at_volume( const char* name, float volume );
	void add_chase_enemy( const core::math::Vector& start, bool is_sentry );
	core::graphics::ShaderHandle set_box_texture( core::ecs::Entity& entity, const char* side, const char* top );    ///< 箱のモデルに絵（横の面・上の面）を貼る
	void update_sentry( std::size_t index );            ///< 屋根の見張りの動き（システムより後）
	/// 傾いた箱（板・手すり）を、上の面の両端で置く。見た目だけ
	void spawn_beam( const chase_stage::Point& low, const chase_stage::Point& high, float width, float thickness, float over, chase_stage::Paint paint );

	// 門の扉 : 盗むと下りて、しばらくすると開く（無いと、2 秒ほどで外へ出られて追いかけっこにならない）
	std::vector< core::ecs::Entity* > gate_doors_;
	std::vector< core::math::Vector > gate_door_positions_;  ///< 閉じたときの底の中心（gate_doors_ と同順）
	float gate_timer_ = 0.f;                            ///< 開くまでの残り時間 (s)。0 なら開いている
	void set_gates_closed( bool closed );

	void raise_alarm( const string_t& cause, const core::math::Vector& position );  ///< 警報 : 門を閉じ、敵を position へ向かわせる
	void set_traps_visible( bool visible );
	void update_chase_shooting();                       ///< 敵の射撃 : 狙う間を置いてから撃つ。当たると足が鈍る
	// --- 追いかけっこの操作（マウスだけで、道具の選択・使用・物への働きかけができる） ---
	enum class ChaseItem { None, Firework, Smoke, Umbrella, Binoculars, Max };
	enum class ChaseFocus { None, Item, Hideout, Leave, EnemyBack, DownedEnemy, Drop };

	struct ChaseInput
	{
		int  wheel = 0;             ///< ホイール（+ : 奥 / - : 手前）
		int  number = -1;           ///< 数字キーで選んだ枠（0 始まり。無ければ -1）
		bool use = false;           ///< 左クリックした（選んでいる道具を使う）
		bool use_held = false;      ///< 左ボタンを押している（傘は、押している間だけ開く）
		bool interact = false;      ///< 右クリックした（見ている物に働きかける）
		bool run = false;           ///< 走る（左 Shift。押している間だけ）
		bool forward = false;       ///< 前（斜め前も）へ進もうとしている
		bool crouch = false;        ///< しゃがむ・立つを切り替えた（左 Ctrl を押した）
		int  lean = 0;              ///< 覗く向き（Q : 左 -1、E : 右 +1。押している間だけ）
	};
	ChaseInput chase_input_;
	ChaseItem  chase_item_  = ChaseItem::None;          ///< 選んでいる道具
	ChaseFocus chase_focus_ = ChaseFocus::None;         ///< いま働きかけられる物
	std::size_t focus_hideout_ = 0;

	/// 働きかけられる物の部品。見ている物は、表面が温かく明るくなり、輪郭に柔らかい光がにじむ
	struct GlowPart
	{
		std::size_t object;                             ///< 0 : 品物　1 から : 敵　その後 : 隠れ場所
		core::ecs::Entity* entity;
		core::graphics::ShaderHandle shader;
		core::Color color;                              ///< 光っていないときの色
	};
	std::vector< GlowPart > glow_parts_;
	std::vector< float > glow_;                         ///< 物ごとの光り具合 (0..1)
	float glow_clock_ = 0.f;
	core::graphics::ShaderHandle item_shader_;

	std::size_t get_hideout_object( std::size_t i ) const { return 1 + chase_enemies_.size() + i; }
	std::size_t get_focused_object() const;             ///< 見ている物（GlowPart::object の番号。無ければ glow_ の数）
	void update_focus_glow();
	core::Color get_glow_color( const core::Color& base, float glow ) const;

	void read_chase_input();
	void apply_chase_input();                           ///< 道具の切り替えと、働きかける物の決定
	void update_chase_focus();
	/// 投げた道具が落ちたか
	bool is_chase_item_used( ChaseItem item ) const { return landed_item_ == item; }
	void draw_chase_item_panel() const;                 ///< 画面の右下 : 選んでいる道具の絵
	void draw_focus_glow() const;                       ///< 見ている物の輪郭の光

	// --- 映像の動き（何が起きたかが分かるように、短くなめらかに見せる） ---
	enum class RunEnd { None, Caught, Down, Escaped };
	RunEnd run_end_ = RunEnd::None;                     ///< 1 回の終わりの演出中か（終わると最初の位置へ戻る）
	float  run_end_timer_ = 0.f;
	float  fade_in_timer_ = 0.f;                        ///< 最初の位置へ戻った後、明るくなるまでの残り時間 (s)
	core::math::Vector run_end_position_;

	core::math::Vector view_from_;                      ///< 視点を動かしはじめた位置（ワールド）
	float view_from_yaw_ = 0.f, view_from_pitch_ = 0.f;
	float view_timer_ = 0.f, view_time_ = 1.f;
	bool  is_looking_ = false;                          ///< 双眼鏡をのぞいているか
	float binoculars_ = 0.f;                            ///< 双眼鏡を目に当てた具合 (0..1)
	int   zoom_step_ = 0;                               ///< 倍率の段 (0..2)
	float zoom_ = 3.f;                                  ///< いまの倍率（段の倍率へ、なめらかに近づく）
	float default_fov_ = 90.f;                          ///< のぞいていないときの視野 (度)
	chase_run::Stamina stamina_;                        ///< 走れる息の残り。走っているかも、ここで決まる
	float breath_timer_ = 0.f;                          ///< 次の息の音までの時間 (s)
	int   breath_count_ = 0;
	bool  is_moving_ = false;
	bool  wants_crouch_ = false;                        ///< 左 Ctrl で切り替えた、しゃがんでいたいか
	bool  is_crouched_ = false;                         ///< しゃがんでいるか（体の当たりも低い）
	float crouch_ = 0.f;                                ///< 目の下がり具合 (0 : 立つ .. 1 : しゃがむ)
	float lean_ = 0.f;                                  ///< 覗き込む傾き (-1 : 左 .. +1 : 右)。chase_lean を見る
	float shutter_ = 0.f;                               ///< 隠れ場所の覆いの閉じ具合 (0..1)

	core::ecs::Entity* thrown_ = nullptr;               ///< 飛んでいる道具
	ChaseItem throw_item_ = ChaseItem::None;
	ChaseItem landed_item_ = ChaseItem::None;           ///< このフレームに落ちた道具（ここで効きはじめる）
	float throw_timer_ = 0.f;
	core::math::Vector throw_from_, throw_to_;

	float steal_timer_ = 0.f;                           ///< 品物が手元へ飛んでくる残り時間 (s)
	core::math::Vector item_scale_;
	float item_switch_timer_ = 0.f;                     ///< 道具の絵を弾ませる残り時間 (s)
	std::vector< bool > gate_closed_;
	std::vector< float > gate_shift_;                   ///< 扉の下り具合 (0..1)

	void begin_run_end( RunEnd kind );
	void update_run_end();
	void draw_run_end() const;
	void begin_view_move( float time );
	void update_chase_view();
	void update_throw();
	void update_chase_visuals();                        ///< 扉・品物・敵の倒れ方（システムより後）

	void update_hiding();                               ///< 隠れ場所への出入りと、見つかって引き出されるところ
	bool toggle_hiding();                               ///< 近くの隠れ場所に入る・出る。何もしなければ false
	void begin_hiding( std::size_t index );
	std::size_t find_hideout_in_reach() const;          ///< 無ければ chase_hideouts_ の数
	void draw_hiding_view() const;                      ///< 隠れ場所の中から見た画面（外がほとんど見えない）
	void search_around( std::size_t index );            ///< 最後に見聞きした所に着いた敵が、周りを見て回る
	void update_lean();
	bool is_open_to_player( const core::math::Vector& from, const core::math::Vector& point ) const;
	void update_crouch();
	void update_run();
	void update_burst( std::size_t index );                                       ///< 連射の続き
	void update_enemy_footing( std::size_t index );                               ///< 敵の足を床に付ける。床が無ければ落とす
	std::optional< float > find_floor( const core::math::Vector& from, float depth ) const;    ///< from から下へ depth までの床の高さ
	std::optional< core::math::Vector > find_climb_goal( std::size_t index, const core::math::Vector& target ) const;    ///< target が階段や板の途中なら、敵がそこを通り抜けて行く先の端
	void lead_enemy( std::size_t index );                                         ///< 歩ける面の外（塔のわき など）にいる相手の、すぐそばまで寄せる
	bool can_reach( std::size_t index, const core::math::Vector& goal ) const;    ///< 敵が goal のそばまで歩いて行けるか
	void draw_over( std::function< void() > draw ) const;                         ///< 画面を覆う物（imgui の前面）より上に、文字を描く
	mutable std::vector< std::function< void() > > draws_over_;
	void update_binoculars();                           ///< 双眼鏡を目に当てる・下ろす・倍率を変える
	void set_crouched( bool is_crouched );
	core::math::Vector get_player_chest() const;
	float get_eye_height() const;
	std::optional< core::math::Vector > find_shot_target( const core::ecs::Entity& enemy ) const;
	core::math::Vector find_lookout( const core::math::Vector& target, const core::math::Vector& from ) const;  ///< 屋根の上の target が見える所

	void update_chase_item();                           ///< 仕掛け・盗む・逃げ切る（システムより前）
	void update_chase_enemies();                        ///< 敵の気づき方・速さ・音（システムより後）
	void reset_chase();                                 ///< 品物と敵を最初の位置へ戻す
	bool can_catch( const core::ecs::Entity& enemy ) const;  ///< 追いかけっこで捕まる近さか（壁越し・高さの違う所は捕まらない）
	string_t get_chase_text() const;                    ///< 画面に出す文

}; // class EnemyAiTestScene

} // namespace blue_sky
