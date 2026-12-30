# TODO - 未着手タスクと進捗

> 全体で残っていること（このファイルの残り・設計の見直しの後回し・古い見直しの文書の残り）は、重要度ごとに [doc/設計上の問題の洗い出し.md](../doc/設計上の問題の洗い出し.md) の「今やるべきこと」にまとめた（2026-11-12）。

## 運用ルール

1. タスクを追加するときはチェックボックス形式で書く
2. 完了したら `[x]` にする
3. セクションが全て完了したら、セクションごと削除してよい

## 影  ブランチ: feature/sun-shadow

設計と広げ方は [doc/影の設計.md](../doc/影の設計.md)。描画全体の直す順番は [doc/描画の改善計画.md](../doc/描画の改善計画.md)（段階 1・2 とシェーダーの整理・表現の実験室は済み。次は、以前の試作を実験室へ移すことと、段階 3）。

- [x] 近く（約 1cm・毎フレーム）と全体（約 2cm・動かない物だけ）の 2 枚に分けた影を、100m の追いかけっこのステージに出す（2026-12-30）
- [ ] 26m のステージと本編にも広げ、古い段分けの影（`ShadowMap`・`shadow_map.hlsl`・`*_with_shadow`）を消す（100m を利用者に見てもらった後）
- [ ] ステージが広がったら、動かない物の絵を段に増やす

## 手描き風の表現の検証  ブランチ: feature/style-lab（develop から）

記録は [doc/手描き風の表現の検証.md](../doc/手描き風の表現の検証.md)。本編で `BLUE_SKY_STYLE=pencil|ink|watercolor`・F6（切り替え）・F7（調整の窓）。

- [x] 筆を 1 本ずつ描く（`stroke`）・手の遅れ（`stroke_lag`）。メッシュから筆のデータを作って帯で描く（`blue_sky/graphics/stroke/`・`media/shader/stroke.hlsl`。文書の 2.4。ブランチ feature/stroke-paint）
- [x] 2012 年の canvas-3d と同じシーン（`canvas_3d`）を、同じ筆の歩き方で、円を帯にまとめて描く（`blue_sky/graphics/stroke/HumanTouch`・`media/shader/human_touch.hlsl`。文書の 2.5）
- [x] 内蔵 GPU での速さを測る（文書の 2.6。`BLUE_SKY_DEBUG_GPU=low`）
- [x] 弱い GPU のために、`stroke` の下塗りを軽くする（筆の跡を先に描いておく `BrushTile`。文書の 2.7）
- [ ] `paint`・`focus` も `BrushTile` で軽くする・`stroke` の残りの約 40 ms（内蔵 GPU）の内訳を調べる
- [x] 筆の走りすぎ（文書の 2.5）を、本編の `stroke` の輪郭の線にも入れる
- [x] 面を塗る筆も走りすぎさせる。下を向くと輪郭だけ見える・スイッチの塗りが崩れる不具合を直す（文書の 2.8）
- [ ] 音楽のビートと、絵の描き直し（1 秒に何回描き直すか）を合わせる（後々でよい。2026-12-18 の利用者の案）
- [x] 曲の拍に合わせて、輪郭の線と丸まる筆を 1 コマずつ描き直す（拍は BGM の音から見つけて BeatProgress に書く。2026-12-22。doc/手描き風の表現の検証.md の 2.9）
- [x] 筆を 1 本ずつ描く表現に、水彩の版（半透明に重ね、にじませる）を足す（`stroke_watercolor`。2026-12-23。doc/手描き風の表現の検証.md の 2.10）
- [x] 自分の体（影だけに使う）を、法線と深度・速度・筆のパスから外す（`ObjectRenderComponent::is_shadow_only`。下や上を向くと体の内側の面が筆で描かれていた。2026-12-23）
- [x] ロック中に起動すると、解除しても窓が表示されず戻せなかった : ロックの解除と画面の構成の変化で窓を今のモニターに置き直し、窓の場所・画面が隠れた状態をログに残す（`App::refit_window`。2026-12-23。原因はロックを試せず未確定。次に起きたらログの「[App] 窓の場所」「[Display] 画面が隠れて」を見る）
- [ ] 建物に近づくと変な所に輪郭の線が出る（昔から。どの場面か利用者に確認中。疑い : T 字の継ぎ目で、平らな面の中の辺が縁と見なされる）
- [ ] ステージの `drawing_accent_scale` が 0 のステージ（多く）でも、筆の表現のときは線が太るようにするか決める
- [x] 筆のデータを裏で作り、最初に描くときに画面が止まらないようにした（2026-12-30。止まる時間は Debug で 8 ミリ秒まで）
- [ ] 空と地面とスキンメッシュの筆・筆の向きを人が決める方法
- [x] 鉛筆・インク・水彩を、本編で切り替えて比べられるようにする（法線と深度のパス＋ポストエフェクト `post_effect/style.hlsl`。揺れは 1 秒 8 回）
- [ ] 表現を絞るか組み合わせるかを決める（利用者が動画 `source/dump/style-lab/boil-*.mp4` を見て）
- [ ] 素材 1 つを「面の色だけ＋描く線」で作り直し、同じ表現で比べる（データの持たせ方の効果を確かめる）
- [ ] 効果が出たら、自前の形式と変換の道具（Blender の Grease Pencil から書き出す案）
- [x] 画面の大きさを変えたときの中間のテクスチャ（2026-12-30）: 描き先にするたびに大きさを確かめて作り直していることを、解像度を変えて確かめた。水彩だけ、前の大きさの絵を引き継いでいたので直した
- [ ] スキンメッシュ・地面・空は法線と深度のパスに入っていない（地面と空は「何も描いていない所」として扱う）

## UI ライブラリ（オプション画面の基盤）  ブランチ: feature/ui-library（develop から）

設計書: `doc/UIライブラリ設計.md`（第 3 版。サブエージェントの厳格レビュー 2 回を反映）

- [x] 現状調査・問題点の洗い出し（A1〜A9 / B1〜B11）・要件・設計
- [x] 設計レビュー 2 回（指摘 25 件＋再レビュー 12 件）を設計書に反映
- [x] core::setting::SettingStore（保留／確定／既定、IMMEDIATE / DEFERRED、グループ反映、snapshot/rollback、入れ替えフック、Config 入出力）
- [x] core::ui 基盤: UIInput / NavRepeater / Theme / StringTable / Renderer（計測・fill_screen）/ Widget / Screen（層・post・入力抑止・階層ナビ・クリップを考慮したヒット判定・フォーカス修復・ヒント）
- [x] 部品: Stack / Label（折り返し）/ Button / Toggle / Slider / Choice / KeyBind / ScrollView / TabView / Dialog / Panel
- [x] blue_sky 側: Renderer（等方スケール）/ UIInputBuilder / Input の生キー API・キー割り当て API / KeyNames / GameSettings / UIOverlayScene
- [x] OptionsScene（3 タブ・適用／既定値／戻る・解像度の確認とロールバック）/ PauseMenuScene 置換、旧 VerticalMenu / WidgetContainer / SelectBox 削除
- [x] GameMain: オーバーレイを積む（push:）・ESC を UI に任せる・表示変更をフレーム末に・F2/F5/Alt+Enter の同期・終了時の保存をストア経由に
- [x] テスト 75 件追加（62 → 137 件。136 成功、失敗 1 件は作業前から失敗していた NeuralNprTest.DmlInferenceSmoke）
- [x] 実機確認（2026-11-08）: ポーズ→オプション→戻るでポーズへ／タブ／スクロール／キー割り当ての入れ替え／解像度の適用→15 秒でロールバック
- [x] 16:10（1680x1050）・ウルトラワイド（2560x1080）での表示 : BLUE_SKY_SETTINGS_DIR で解像度を変えて起動し、オプション画面が画面に収まり正しく並ぶことを描画結果で確かめた（2026-11-10）
- [x] 目標地点への移動（壁・ゴールが動くイベント）: 0-1・1-1・1-2・2-0・2-1 で着いて止まることを確かめた（5ebff4eb の BLUE_SKY_DEBUG_PRESS_SWITCHES）
- [x] キー割り当ての前進と右が入れ替わっていた : コードの既定（前進 W・右 D）は正しく、以前のキー入れ替えの確認の結果が古い設定ファイル（source/settings.config）に残り、%LOCALAPPDATA% へ引き継がれていた。2 行を消して既定に戻した（2026-11-10）
- [x] フルスクリーンをボーダーレス（画面いっぱいの縁なしウィンドウ）にした（2026-11-10）: 排他フルスクリーンは 4K モニター 3 台の開発機で、切り替え 1 回に 17〜50 秒かかり、抜けるときに止まって終了できないことがあった。ボーダーレスでは切り替えは一瞬、フルスクリーンのまま 1280x720 → 1600x900 に変えられ、Alt+Enter の往復・終了も確かめた
- [x] 実機（機器）が要る確認 : パッド操作は設計整備の対象外とした（2026-11-10、利用者の判断。開発機にパッドが無い）。パッドを使う作業（XInput など）を始めるときに、つないで確かめる
- [x] 設計書 2.2 の後続のうち対応したもの : Alt+Enter の抑止（MakeWindowAssociation、86ed6344）、MSDF グリフキャッシュの O(1) 化（f404201f）、キー待ち中のホットキー抑止（34541b28）
- [ ] 機能の追加（設計上の問題ではない後続）: XInput、パッドのボタンアイコン、ハードウェアシザー、HUD への適用
- [x] タイトルシーンが起動直後に落ちる不具合 : 67dca1c5 で直した。全 15 シーンを起動して落ちないことを 2026-11-10 に確かめた

### 設計上の問題の洗い出し（2026-11-10）

一覧: `doc/設計上の問題の洗い出し.md`（UI ライブラリ・描画基盤・アプリへの組み込みの 3 範囲、60 件）

対応状況は一覧の冒頭の「対応状況」節が正（番号とコミット）。

- [x] A（今すぐ直す不具合 11 件）: すべて対応。ただし A9 はデバイスロストを知らせて終了するまで（復旧は B20 と一緒に）
- [x] B（構造の問題 28 件）: 困りごとはすべて対応、A9 の復旧も（B23 の非同期の読み込みは後続。下の見直しを参照）。B19 は d686edf3（抽象層に D3D11 の型なし）と 1bba4f84（Effects11 をやめて自前で読む）。B3 の 2 次元の計測は 4cad6f57、B27 の Raw Input は a0a074bf・9f2521ec。B28 は 7a418118・12888db6・60d9b151・be50ed76・87abd1c4 で core::Service・Direct3D11::get_instance・すべてのシングルトンを削除
- [x] C（品質の改善）: すべて対応（c3fbbd9d・a259d986・dcb91898・8f1df39f・aeac9c46・5331914b・d5b11a22・89074b8d・797a1683）。項目ごとの根拠は一覧の「3 章の各項目と、対応した根拠」
- [x] 一覧の外で見つけた不具合 : ECS のシーンの 3D が真っ黒（95aee6ab）、canvas_test が落ちる（87abd1c4）
- [x] 39 件の見直し（2026-11-10 14:35）: 「一部だけ」だったものを直した。B11 クリック判定を ClickTracker に（a777beb0）、B26 設定ファイルの 2 つ目以降のキーも割り当てられるか判定（64a0fd37）、A9 ResizeBuffers のデバイスロストも復旧の経路へ（5dd8b997）、A3 設定ファイルの読めない行・値をファイル名と行番号付きでログに（57d2af07）、A5 シェーダーの監視を開発ビルドだけに（71899d62）、B20 create_named の説明の誤り（228d76e3）、B7 遷移の要求に引数（"push:options?tab=controls"、518344cb）。テストは 332 件が通る
- [ ] B23 の残り（後続）: 非同期の読み込みは仕組み（AsyncLoader・start_texture_load_async）だけで、まだ使っていない（3bdcf18d で説明に明記）。シーンの読み込みを別スレッドにするときに使う
- 入れないと決めた直し方の案（理由は一覧の対応状況の表）: B4 の TextKey 型・代わりの言語、B5 の on_value_changed、B9 の LabeledRow の継承をやめる・タブの見出しを部品に
- テストは 284 件が通る。全 15 シーンを起動して落ちない。Effects11 の置き換えの前後を全 15 シーンで画素ごとに比べて違いなし（2026-11-10）
- [x] Raw Input で OS の入力が届くこと : 開発用の BLUE_SKY_RAW_INPUT_SINK（2a2dc0ec）で背面でも受け取るようにし、SendInput のマウスの移動と F24 のキーが WM_INPUT → ゲームまで届くことをログで確かめた（2026-11-10。画面のロック中のため前面での確認の代わり）
- [x] 画面で確かめる: 文字の色（9ed89881）、文字の大きさ 160%（b9f40890）、横長画面（76fda1fc）。描画結果の PNG 保存（BLUE_SKY_CAPTURE_FRAMES）で、画面がロック中でも確認した
- [x] アウトライン付きの文字の端の 1 画素幅の縦線 : MSAA で UV が外挿されていた。centroid で直した（1945a242）
- 確認の手順（画面がロック中でも使える）: 環境変数 BLUE_SKY_START_SCENE / BLUE_SKY_START_OVERLAY / BLUE_SKY_CAPTURE_FRAMES / BLUE_SKY_CAPTURE_DIR を付けて起動すると、指定フレームの描画結果が PNG になる。落ちたら log/crash.log に呼び出し履歴

- [x] ゲームから Direct3D 11 を見えなくした（2026-11-12、feature/hide-direct3d-from-game）: 定数バッファ・頂点の置き場・テクスチャの読み戻し・デバッグ表示・VR を抽象の窓口に、フェードの状態を blue_sky::Fader（GameMain が持つ）へ。決まりは test/graphics/Direct3DBoundaryTest（doc/描画の窓口の分割.md の 7 章）

### 画像による装飾（2026-11-10）

記録: `doc/UI画像対応と既存コードの修正.md`（何がまずくてどう直したか。レビュー指摘 19 件中 15 件を対応）

- [x] Brush（単色／画像・9 分割・切り出し・切り取り・代用）、Image 部品、テーマの Brush 化と用途別の面、テーマファイル（専用パーサ）、先読み
- [x] UI 用のテクスチャ読み込み（乗算済みアルファ・ミップなし・UNORM）と sprite_premultiplied technique
- [x] 既存コードの修正: is_transparent を GameMain が無視していた／Sprite の整数の切り出し・null・重複・既定引数／sprite.hlsl の文字化け／矩形の丸め／9 分割の角の太さ
- [x] 9 分割の辺・中央を並べて埋める（`edge` / `center` = stretch / repeat / round）。模様のある枠が引き伸ばしで崩れないように
- [x] サンプルテーマ（`media/ui/sample_theme.txt`、設定 `ui.theme` で有効）と生成スクリプト `tools/ui_sample/make_ui_sample.py`。テスト 53 件追加（190 件中 189 成功）
- [x] 再レビュー（12 件）を反映: Sprite の Map 前ガード、オーバーレイの描画範囲を純粋関数化（隠れた不透明も考慮・ベース非描画時のクリア）、丸め規則の共有（PixelSnap.h）、切り取りの物理ピクセル揃え、中央を描かない（center = none）ほか
- [x] 後続のうち対応したもの : Sprite のバッチ化（c1f1d86c）、画像のハンドル化・寿命管理（ResourceManager のハンドル、979b2c32）
- [ ] 機能の追加（設計上の問題ではない後続）: シザーによるクリップ、部品別スタイル、@2x 素材
- [x] 調査: enemy_ai_test の操作タブのキー欄の上の細い縦線 : 操作タブを描画結果で撮り、画素で探して出ていないことを確かめた（2026-11-10）。MSAA で文字の UV が外挿されていた件（1945a242）と同じ原因だった

## ライセンスの表示（配布の前に）

一覧: `doc/ライセンス.md`（配布物に入る／入らない・要確認の点）。同梱するファイル: リポジトリの直下の `THIRD_PARTY_NOTICES.txt`

- [x] 使っているライブラリ・素材の洗い出しと、手元の原文からの THIRD_PARTY_NOTICES.txt の作成（2026-11-11）
- [ ] 配布の前に: THIRD_PARTY_NOTICES.txt を配布物に同梱する。「【要確認】」（19 か所: ogg・vorbis・Boost・libxml2・ONNX Runtime・DirectML などの原文、版）を配布元で確かめて埋める
- [ ] 配布の前に: FBX SDK の表示の文を利用規約か About・クレジットの画面にも入れる（または FBX SDK を exe から外す）。ONNX Runtime の ThirdPartyNotices.txt を同梱し、DirectML.dll の再配布の条件を確かめる
- [x] MIDI の音源を再配布できるものに替えた（2026-11-11）: `FluidR3_GM2-2.SF2`（「DO NOT REDISTRIBUTE」の注記）をやめ、Debian の fluid-soundfont-gm 3.1-6 の `FluidR3_GM.sf2`（MIT、同じ Fluid R3）を読む。約 142 MB なので管理外にし `tools/soundfont/fetch_soundfont.py` で入手（SHA-256 を確かめる）。doc/ライセンス.md の 4.7・THIRD_PARTY_NOTICES.txt の 20
- [ ] 配布の前に: 素材を確かめる。`takarajima.mid`・`SGM-V2.01.sf2`・`FluidR3_GM2-2.SF2`・`uzura.ttf` は外す。`FluidR3_GM.sf2` を入手して入れる。Rounded M+ のライセンスを確かめる

## 敵AI（システミック）縦スライス  ブランチ: feature/enemy-ai-perception → feature/enemy-ai-navmesh → feature/enemy-ai-navmesh-port（develop へ取り込み）

設計は `doc/システム階層スタック.md` / `doc/動詞とゲームシステム.md`。S2 知覚 + S3 警戒状態機械 + パトロールの最小実装。

- [x] 判定の純関数化＋単体テスト（`blue_sky/ai/EnemyPerception.h`：視界錐内外・awareness・状態遷移、`test/ai/EnemyPerceptionTest` 12ケース）
- [x] Component（Perceivable/Perception/Alert/Patrol）＋ System（TargetRegistry→Perception→Alert→Patrol）を ECS 実装
- [x] 検証シーン `EnemyAiTestScene`（scene 名 `enemy_ai_test`）＋視界錐/経路/最終視認の Bullet デバッグ可視化。起動は `blue-sky.config` の `debug.start_scene` を `enemy_ai_test` に（ローカル）
- [x] **ECS 自動登録バグ修正**（`ComponentTypeId` 32bit 切り捨てで x64 の on_add_component 経路が全滅していた）。回帰テスト `test/ecs/EnemyAiSceneEcsTest`。詳細は lessons.md
- [x] navmesh 統合（Recast & Detour）でパトロール/追跡を経路化＋オフメッシュ接続（階段/橋で階層移動）
- [x] 聴覚（音イベント）＝ `hears_noise`（走行音・花火）／警報伝播 `AlarmPropagationSystem`
- [x] S4 プレイヤー動詞の接続: 花火（陽動）・煙玉（視線遮り）・無力化・死体運搬
- [x] 発見後の脅威（プレイヤー HP・敵の射撃・被弾フィードバック＝発砲元→照準の画面ビーム）
- [x] **縦軸のコスト**: 落下ダメージ（8m/s まで無傷 → 17m/s ≒ 15m 落下で即死）＋ 傘（RMB 長押しで終端速度 3m/s・所持数制・拾い物で補給）。これで `fly_fuel` に初めて意味が出る
- [x] **対空タイプ**（`EnemyKind::AntiAir`）: 上方 70deg まで見る（真上は死角）／水平 45deg・視程 26m。橋の真下と南の接近路に配置
- [x] 追いかけっこだけを試す小さいステージ `enemy_ai_test_chase`（盗んで逃げる。2026-12-29 に安藤さんの 2 回目の感想で作り直し）: 26m 四方の路地と屋根・門 3 つ・敵 2 体。配置は `source/blue_sky/chase/ChaseStageLayout.h`（道・仕掛け・階段の寸法・消費する物なしでクリアできることは `ChaseStageLayoutTest` が見張る）
  - 高さ : ジェットと風船は使わない（`chase_uses_jet` を true にするとジェットが戻る）。跳べるのは 0.6m。1m 以上高い屋根へは、板 3 本か、鉄の外階段 2 本（1 段 18cm・奥行き 28cm。跳ばずに登れる）から上がる。同じ高さか低い屋根へは跳び移れる
  - 道の得と損 : 天井の穴は仕掛けが無いが、板の上が見張りから丸見えで、遅く、きしむ。北の入口は近いがセンサー。南は床スイッチを避けて歩く。近道の路地には、歩いても響く鉄板。屋根から跳ぶと北の門のセンサーを越えられるが、けがをする
  - 敵 : 路地の 1 体は巡回、屋根の 1 体は「天井の穴」と「東の門・南の屋根」を交互に見る。腕が 0.7 秒で上がり、「カチッ」から 0.3 秒後に撃つ（`chase_arm_time`・`aim_time` と `chase-gun-aim.ogg` をそろえる）。当たると 3 秒間、速さが半分。2 体が同時に構えはじめない
  - 状態の見せ方 : 画面の印と文字は出さない（画面の外の敵は、音だけが手がかり）。敵自身の灯（水色・黄・橙・赤）、目の形、首・腕・前のめりで示す
  - 隠れ場所 6 つ。見られて入ると引き出される。品物が無いことには、台の方を 1 秒見た敵だけが気づく
  - 操作はマウスだけでできる : ホイール（1〜4 キー）で選ぶ・左クリックで使う・右クリックで働きかける
  - 自動操縦で比べた結果（7 通り × 出発の時刻 5 つ）: 気づかれずに成功したのは、南の入口→東／西の門が 5 回中 2 回ずつ、天井→東／西の門が 5 回中 2 回ずつ。屋根から逃げる道は、見つかって逃げ切りが 1〜2 回。北の入口を走り抜けるのは 0 回
- [ ] `enemy_ai_test_chase` を安藤さんが遊んで判断する : 道を選ぶ楽しさ・撃たれる怖さ・難しさ（北の入口は厳しすぎないか）・灯だけで状態が分かるか・音の聞こえ方
- [x] 覗く（Q・E を押している間だけ、顔を左右へ出す。`blue_sky/chase/ChaseLean.h`）: 体が隠れていれば、覗いても見つからず、撃たれない（安藤さんの指示で、顔だけ見つかる形から変えた）。壁の中へは入らない
- [x] しゃがむ（左 Ctrl を押すたびに、しゃがむ・立つが切り替わる。走ると立つ）: 体の当たりが 1.6m → 0.9m、遅く、足音が小さい。頭の上がつかえていると立てない。場面は、低いれんがの壁 4 つと、中庭から西の門の前へ出るくぐり穴（敵は通れない） しゃがんで歩く速さは 1m/s（立つと 3m/s）、敵から見える距離と気づかれる速さは半分（見つかって追われている間は効かない）。数字は `blue_sky/chase/ChaseRun.h` の 2 つ。安藤さんが遊んで調整する
- [x] 「隠れても弾が当たる」を直した : 視線と弾の判定が体の 0.6m 手前で終わり、体を寄せた壁・薄い板が無視されていた。プレイヤー自身の剛体だけを通り抜けて、体の所まで調べる（`PerceivableComponent::is_traced_to_end`）。撃つ側は、目と銃の肩の両方から届くときだけ撃つ。狙いが外れると、力の抜ける音が鳴る。ほかの検証ステージは、これまでの判定のまま
- [x] 音をすべて専用に作り直した（使い回しをやめた）: 足音は敷石・屋根・鉄の階段・鉄板・板で違う。ロボットは状態ごとに独り言を言う（路地は低い声、屋根の見張りは高い声）
- [x] ロボットに絵を貼り、腕と銃の面が重なってちらつくのを直した
- [x] 走る操作（安藤さんが選んだ形。`blue_sky/chase/ChaseRun.h`）: 左 Shift を押している間だけ、前へ進むときに走る。約 6 秒で息が切れ、息の音で伝える。歩き 3m/s・走り 5m/s（品物を持つと 4.7m/s。敵は 4.3m/s で追う。数字は `blue_sky/chase/ChaseRun.h`）。しゃがんでいれば立ち上がって走る。覗いている間・撃たれて足が鈍っている間は走れない
- [x] 撃たれるまでの長さ : 姿が見えはじめてから約 3.2 秒（以前は約 1.8 秒）。見つかる 0.8 → 構えはじめる 0.6 → 撃つ 1.8
- [x] 弾のすり抜け : 敵が壁の中へ入れていた（箱の中が、歩ける床として残っていた）のが原因。箱の中を歩けないようにし、銃口からの筋も調べる。外れた弾の筋は、当たった壁で止める
- [x] 隠れても、最後に見た所まで敵が必ず来る。着いたら見回し、まわりと隠れ場所の中を見る。同じ所に居続けると見つかる（ゴミ箱で約 21 秒・段ボールで約 23 秒）。屋根へも、外階段と板から上がる（`blue_sky/chase/ChaseStageLayout.h` の `climbs`・`roof_lookouts`）
- [x] 敵が宙に浮く : 敵には重力が無く、足元の床も見ていなかった。毎フレーム、本当の床へ足を付け、床が無ければ落とす。屋根から飛び降りる・屋根から屋根へ跳び移る道（`climbs` の `Drop`・`Jump`、弧は `blue_sky/ai/JumpArc.h`）を足し、どちらの敵もすべての屋根と地面を行き来できる。見張りが地面まで降りるのは、自分で見つけた相手を追うときだけで、探し終えると持ち場へ戻る
- [x] 赤い灯（見つけて追っている）の敵の決まり（安藤さんの指示の順）: 見つけたら、まず足を止めて連射する。弾が届かなくなったら追いかける。構えている途中で陰に入られても、銃が上がりきっていれば、最後に見た所へ数発撃つ。階段・板の途中・塔のわき・低い壁の裏・木箱の上にいる相手にも寄って行く。赤いまま 2.5 秒進まず撃ちもしない敵がいたら `log/blue-sky.log` に「赤い敵が進んでいない」と状況を残す
- [x] 敵を気絶させた後、もう 1 体が赤いまま動かなくなるのを直した : 気絶した敵が「見つける対象」に登録され、起きた後・やり直した後も残って、仲間を見つけ続けていた（登録をやめ、倒れている間だけ、オレンジで 1 回調べに行く）。花火でも赤くしない。屋根のふちの段で、落ちては戻るのを繰り返すのも直した。止まる敵を探す自動操縦には、気絶と花火も混ぜること
- [x] 開始の位置を、高さ 12m の展望塔にした（ほかの屋根は 3〜4.6m）。中央の建物のまわりの巡回の道 4 辺・屋根の見張り・中庭・品物が見える（巡回の道の 76%。残りは塔の真下と赤い塔の陰）。向こう側が見えるように、中央の建物の南と東のふちを 2.7m に下げた。塔からは 9m → 6m → 3m と下りる（歩けば無傷。一度下りたら戻れない）。9m の段の下は敵も通り抜けられる
- [x] 煙玉の見た目を、煙のかたまりの絵（`smoke.png`。計算で作る）を貼った板 96 枚の重ね合わせにした。壁で止まる・物との境目をぼかす・日なたと陰・5 秒の遮りに合わせて薄れる。屋根に投げると屋根の上から上がるようにした（遮る球も同じ高さ）
- [x] 粒子の効果を共通の部品にした。設定 `blue_sky/effect/ParticleEffect.h`（粒の出し方・動き・絵・色）を 1 つ書き、Entity に位置と `ParticleEffectComponent`（設定入り）を付けると出る。`fade_time` を入れると薄れて消える。描くのは `ParticleEffectRenderSystem`（描く System の最後）。煙玉は `blue_sky/chase/ChaseSmoke.h` の設定。まだ無いもの : 光を足す描き方（火花・炎）、出し続ける効果、動く物に付いていく効果。古い実験用の `ParticleSystemComponent`（試験用のシーンとテストだけが使う）は残してある
- [x] System を外から関数で呼ぶのをやめた（本編も。2026-12-29）: 頼みごとは部品に書き、System は `update()` だけで動く。順は `SystemPhase.h`。決めたことは `doc/ECS移行計画.md` の 7 章
- [x] コンポーネントをデータだけに、System を働きごとに（2026-12-29）: 音は `SoundSystem`、スイッチの動きは `StageActionComponent`、`TargetMover` は廃止。`doc/ECS移行計画.md` の 7.1
- [x] 追いかけっこのステージを `Scene/ChaseScene` に分け、処理を System に移した（2026-12-29）: コンポーネントは `component/chase`、System は `system/chase`（順は `ChasePhase.h`）、共通の操作は `ecs/chase/ChaseGame.h`。テストは `test/ecs/ChaseSystemsTest.cpp`
- [x] 手描き風の表現を、追いかけっこでも F6 で切り替えられるようにした（既定は「なし」。2026-12-29）: `StyleRenderSystem`。使い方は `doc/手描き風の表現の検証.md`。「筆を 1 本ずつ描く」は、引き伸ばした後の大きさに合わせて筆を作る。遠くの白いロボットは、線が重なって暗く見える
- [x] ECS の原則に合わない残り（2026-12-30、同 7.1 の終わり）: 種類ごとの決まりを `object_rules` へ、描く System は `RENDER_PRIORITY` 以上の優先度で分ける
- [x] 連射 : 構え終わると 12 発を 1 秒ほどで撃つ。はじめは手前の地面、だんだん体へ寄る。1 発は体力 8、3 発続くと足が鈍る。0.4 秒で陰に入れば体力 12 ほどで済む。数字は `blue_sky/chase/ChaseBurst.h` の 4 つ
- [x] 隠れ場所の覆いを、画面の端から端までに。案内の文字は、覆いと双眼鏡の縁の上に描く（`draw_over`）
- [x] 双眼鏡（道具。左クリックでのぞく、ホイールで 3・6・10 倍）。のぞくと、丸い視界の外が黒くなる（`blue_sky/chase/BinocularView.h`）。本編の望遠鏡の消えていた黒い縁も、これで戻した
- [x] 優先 2 の残り（2026-12-29。花火は 2 個まで）: 触れると落ちる・転がる植木鉢と空き缶（敵に気づかれる）。空き缶を拾って投げる（ボタンを押す長さで強さを変える）
- [x] 優先 3（2026-12-29）: 隠れ場所の内側を描く（`HideoutViewSystem`）。近くの面が切れて向こうが見えるのも直した（カメラの手前の限りを 3cm に）
- [x] 高い所を渡る怖さ（2026-12-29）: 100m のステージに、高さ 16m・幅 0.5m の細い渡り道を 3 本。前ぶれの音の 0.9 秒後に風が横から押す。立ったままだと落ち、しゃがむか風上へ踏ん張れば耐えられる（`BalanceSystem`）。選んで挑む近道で、通らなくてもクリアできる
- [x] 捕まった理由を文字なしで（2026-12-29）: 気づかれた瞬間を見せ直す（`ReplaySystem`）
- [x] 100m 四方のステージ（2026-12-29）: `enemy_ai_test_chase_large`。26m の `enemy_ai_test_chase` は残し、F8 で行き来する。配置は `blue_sky/chase/ChaseStageLayoutLarge.h`、条件のテストは `test/scene/ChaseStageLayoutLargeTest.cpp`。敵 10 体、品物への道 3 つ、門 3 つ
- [x] 100m のステージの仕掛け（2026-12-29）: 見ている間は通れない門番 2 体（音で持ち場を離れ、約 45 秒で戻る）・缶か石を当てると鳴る鐘 4 つ・遠くの屋根へ滑り降りる滑車 4 本（`SentrySystem`・`BellSystem`・`ZiplineSystem`）
- [x] 投げる操作の統一（2026-12-29）: 缶・花火・煙玉を同じ操作で投げ、飛ぶ道の粒と落ちる輪で強さを見せる。パチンコと石で、遠くからロボットの背中の赤いスイッチを押して止められる
- [x] 床の素材 × 動き（しゃがむ・歩く・走る）で変わる足音（自分と敵。2026-12-29）
- [x] 細い渡り道のトレードオフ（2026-12-29）: 幅を 0.5m から 0.3m にし、しゃがむと落ちにくいが遅く、走ると速いが風で落ちやすい
- [x] 室外機のテクスチャ（2026-12-29）: `make_unit`（`tools/chase_assets/make_chase_assets.py`）と、箱のシェーダーの `fit` 4
- [x] 捕まった後の見せ方（2026-12-29）: 自分の目に映っていた画面を巻き戻して、気づかれた瞬間の景色を見せる（`ReplaySystem`・`ecs/chase/Replay`）。プレイヤー自身は画面に出さない
- [x] 手応えと危険（2026-12-29）: 銃は遠いほど当たりにくい・けが（走れない）と深手（歩くのがやっと）・落下のけが・ゆっくりの回復・走り出しの加速・動くほど見つかりやすい・後ろの敵の音。止めたロボットは起き上がらず、隠れ場所へ押し込める（`EnemyMotorSystem`）
- [x] 音の種類ごとの届き方（2026-12-30）: つぶやき・叫び・銃声・足音などで、聞こえる距離と小さくなり方を分ける（`media/chase/sound.toml`・`core/sound/DistanceModel.h`）。512KB より大きい鐘の音に、向きと距離が付いていなかったのも直した
- [ ] 音の響き（残響）: 遠い音ほど響きの割合を増やす。種類ごとの届き方を耳で確かめて、足りなければ作る
- [x] 道具と動き（2026-12-29）: 煙玉・花火の数の制限と落ちている道具、投げる物は落ちる所が光るだけ、パチンコの照準と手ぶれ（`SwaySystem`）、3D の傘（着地まで開き、左クリックで閉じる）、花火を「6」の形に、よじ登り（`ClimbSystem`）
- [x] 配置（2026-12-29）: 開始の塔を角へ・隠れられない障害物を半分に・室外機の山は屋上だけ・トタンと車・段ボールの中の見え方
- [x] すぐに「見失った」と言う（2026-12-29）: 見えなくなってからも追い、探しても居ないときに 1 回だけ言う（`PursuitComponent`・`EnemyVoiceSystem`）
- [x] 窓と階（2026-12-29）: 窓が約 2.1m ごとに並び、3.2m の 1 階に 2 段入って建物が小さく見えていた。窓を 1 階に 1 段・横は約 2.8m ごとにし、れんがも約 7.5cm の段にした。建物の高さ（1〜6 階）は変えていない（箱のシェーダーの `fit` 5 と `storey`）
- [x] ロボットの種類と門番（2026-12-29）: 銃を撃つ（暗い緑）6・撃たない（白とオレンジ）4・門番（黄と黒のしま、一回り大きい）11 の計 21 体。門番は持ち場を離れず、物音で 14 秒だけ目をそらす。主な道は、門番の目をそらさないと通れない（`RobotKind`・`SentrySystem`）。東門・西門・外階段・鉄橋は、自動操縦で「そのままでは通れない・目をそらせば通れる」を確かめた。路地 4 本・北門・台の下・四つ辻は、配置のテストと画面だけ
- [x] 気づくまでの猶予（2026-12-29）: 反応してから見つかるまで、3m 以内 0.8 秒〜12m 以上 1.6 秒（門番の目の前は 0.2 秒。`chase_run::get_notice_time`）
- [x] 見られずに隠れたら、いつまでいても見つからない（2026-12-29、利用者の決定）: 敵は隠れ場所の前まで来るが、中は開けない。はっきり見つかった後で、入る所を見られたときだけ引き出される。上の「同じ所に居続けると見つかる」はやめた
- [x] しゃがむ・隠れると、けがの 1 秒後から体力が 1 秒に 25 戻る（2026-12-29）
- [x] 狙いの見せ方（2026-12-29）: 集中線を中心まで・スイッチを捉えると金色の輪・投げる物の落ちる所は光の線の輪・石の跡と土ぼこり・ズーム約 3.4 倍（`TrailSystem`・`ecs/chase/GlowLine.h`）。印が付いていれば、斜めからでも必ず押せる
- [x] 北の門のセンサーを外した（2026-12-29、利用者の決定）: 出ればクリアなので、出口で警報が鳴っても遊びが変わらない。100m のステージだけ。26m には残す
- [x] 倒れた仲間を見つけたロボットは警戒する（2026-12-29）: 調べ終えて巡回に戻っても 40 秒は灯が黄色のまま、1.43 倍遠くまで見え、気づく猶予が半分（`PursuitComponent::wary_timer`）。警戒中に見える距離の倍率は、巡回・見張り・門番で共通（巡回 18→25.7m・見張りと門番 14→20m）。26m のステージは変えない
- [x] 落ちるときの風の音と視野（2026-12-29）: 約 1m 落ちた所から風が鳴りはじめ、視野が 90 度から 111 度まで広がって揺れる。傘を開くか着地するとおさまる（`FallViewSystem`）
- [ ] 100m のステージを人が遊んで確かめる : 敵を止めた自動操縦では、3 つの道 × 3 つの門の 9 通りとも通れた。敵がいると、隠れることを知らない単純な操縦では 27 回中 1 回しか逃げ切れない（26m のステージでは 27 回中 0 回。うち 3 回は操縦の失敗）。門番・鐘・滑車を足した後は、100m で 9 回中 2 回（操縦は道具を使わない）。難しすぎないか、渡り道の怖さ、音の聞こえ方は、手で遊んで決める
- [ ] シーンを替えるたびに、シェーダーの Handle が 32〜38 個ずつ残る（`enemy_ai_test` でも起きる。100m のステージより前からの問題の見込みで、原因は未調査）
- [ ] 後でする（まだ始めない。メモだけ）: 動くこと自体の気持ちよさ（手本はミラーズエッジ）。2026-12-29、game セッションから届いた要望
- [ ] 面白さが固まったら、画像と音を実写・録音の素材や手描きに替えるか決める
- [ ] **手描き風の設定を 1 つの見た目として残し、いくつかの場面をつないで動画にする**（2026-12-30、利用者の案。まだ始めていない）: 遊びながら作った設定（輪郭を太く・筆を細かく・下塗りを大きく・彩度と陰を最大に）は、`source/dump/手描き風の記録/遊びながら作った設定_2026-12-30.txt` と画面に残した。ゲームとしては見づらいが、表現として面白い。すぐ呼び出せるよう、表現の 1 つに足すところから
- [x] **ステージの情報を、C++ のコードからファイルに外部化する**（2026-12-29、利用者の依頼。2026-12-30 に 100m のステージを済ませた）: `source/media/chase/large.toml`。書き方は `doc/追いかけっこのステージの書き方.md`。乱数で置いていた隠れ場所・障害物・缶・道具は、その結果をファイルに固定した（建物を 1 つ動かしても、ほかの物が散らばり直さない）。前の配置と 1cm 以内で同じことを確かめた（違いは、正方形のコンクリート塊 1 組の向きだけ）。開始の塔・赤い塔・鉄橋・渡り道・外壁と、26m のステージは、コードに残した
- [x] **探索すると、世界とお話が分かる要素をステージに入れる**（2026-12-29、利用者の依頼。屋上と詰め所は試作済み。遊んだ感想待ち）: 読まなくてもクリアでき、寄り道するほど分かる形。文では説明せず、置いてある物と場所で伝える。飛ぼうとした人の跡（屋上）・暮らしの跡（住まい）・没収された物（門番の詰め所）・盗む品の正体（塔）。どれも遊びの役目（目印・抜け道・補充）を兼ねる。まず屋上と詰め所の 2 か所で試す。**2 か所は作った** : 西の 3 階の屋上に、傘 → 小さい翼 → 空の台と並ぶ作業場と助走の板、外壁のてっぺんの手前に引っかかった大きな翼。南東の門番の裏の中庭に、取り上げた物がきっちり並ぶ棚と、折れた翼。どちらにも道具がある（`Layout::props`）。**残りの 2 か所も作った** : 北の 1 階の屋根の住まい（2 人分の寝床・空の台・消えた灯・翼の形に切り取られた干し布）と、塔の部屋（黄色い品物から電線が延びて灯がともり、盗むと消える。`ItemPoweredComponent`）。台と灯は同じ形で、黄色い品物がこの家の明かりだったと分かる。この筋は仮の案。**利用者の判断（2026-12-29）: 住まいは生活感があってよい。ただし世界観がまだ定まっていないので、小物や物語に関わる物をこれ以上足すのは、いったん止める**（今ある物は残す。翼の形の直しもしない）
- [x] **床の赤い板の全体を光らせる**（2026-12-30、利用者の指摘「棒をいくつか重ねているだけ」）: `HaloComponent::half_width` を入れると、上を向いた面の全体が光る。棒を並べるのをやめ、板 1 枚に光 1 つにした
- [x] 床の赤い板の光（2026-12-29、利用者の依頼）: 板の上に太い棒のにじみが別に浮いて見えたので、柵と同じ白い芯の線を、板の面に並べる形にした
- [x] 壁越しの音・鐘の音は、利用者が耳で確かめて「これで OK」（2026-12-29）。重さも実測した : Debug 版で、さえぎりを調べる処理が 1 フレーム平均 0.36ms（最大 0.82ms、8 体に追われ、音 24 個）、音を作る処理が 10ms ごとに平均 0.74ms
- [x] 光る硬貨（2026-12-29）: 道しるべ・滑車・渡り道に置いて試したが、**ゲームらしくなりすぎる**という利用者の判断で外した。戻すならコミット 35c20628 から取り出す
- [ ] **石や缶を当てると割れる瓶を、1 か所だけで試す**（2026-12-30、利用者の依頼。作り終えて、遊んだ感想待ち）: 南西の門番の脇の壁の棚に 3 本。割れると門番が瓶の方を向き、反対側をしゃがんで抜けるか、背中のスイッチを押せる。操縦で確かめた : 割れば抜けられ、割らなければ捕まる。瓶を使わない道も残る。ゲームらしくなりすぎるなら外す（`Layout::bottles` の 1 か所と `NoisePropComponent::Kind::Bottle`）。よければ、植木鉢も石で割れるようにする・窓を足す
- [ ] アイデア（まだ決めていない。2026-12-29、利用者）: **探索や動くこと自体の楽しみ** : ①光る小物を集める（続けて拾うと音が上がる。見えにくい所への道しるべ。上の「お話の要素」と兼ねる） ②目標のほかの金品も盗める（危険と引き換え） ③パチンコで瓶・窓・看板・灯りを壊せる（音で敵が寄る。灯りを消すと見つかりにくい）。始めるなら①と、割れる瓶・窓から
- [x] **筆を 1 本ずつ・水彩の表現を速くする**（2026-12-30）: 100m の Debug 版で stroke 77 → 21ms・水彩 98 → 31ms、Release 版で 5.1 → 3.7ms・7.1 → 5.1ms。絵は同じ。記録は doc/手描き風の表現の検証.md の 2.11。残り（内蔵 GPU で足りないとき）: 建物の裏に隠れた区画を省く
- [x] Direct3D の検査機能が、手描き風で毎フレーム誤りを出していたのを直した（2026-12-30）。検査機能の知らせは、同じ文を 1 回だけ `[Direct3D]` でログに出す
- [x] シーンを切り替えるたびにシェーダーとメッシュが溜まるのを直した（2026-12-30）: 共通のシェーダー・空と地面のモデル・physics_test の複製。何度往復しても、生きている数は増えない（ログの `[Resource]`）
- [x] 植木鉢も、石や缶を当てると割れる（2026-12-30）
- [x] 外周の壁の模様の繰り返しと、門の外の景色（2026-12-30）: 壁に打ち継ぎの色の違い・しみ・雨だれ（`box_surface.hlsl` の `BoxSurfaceWeather`）と柱型・帯。壁の向こうに、くすんだ色の町（当たりは無い）。遊んだ感想待ち
- [x] 設計の見直しと整理（2026-12-30）: 規則と配置を `blue_sky/chase` へ・`ChaseScene` を 3 つのファイルに・複製の持ち主 `ClonedResources`・使われていないコードを消す。`chase::find_game` は 1 フレームに約 50 回組み立てるが、100m の Release で 1 フレームの仕事全体が 1.2ms なので、そのままにした
- [x] 長い関数を、まとまりごとに分けた（2026-12-30）: `App::WinProcImpl`・`ObjectFactory::create_object`・`GameMain` のコンストラクタ・`PatrolSystem::update_entity`・`build_strokes`・`make_large_layout`。筆のデータ・100m の配置の全項目・巡回の軌跡が、分ける前と完全に同じことを確かめた。巡回のテスト `PatrolNavTest` を足した
- [x] 障害物の向こうの音を、こもらせる（2026-12-29）: 耳から音源へのレイで、さえぎられた割合を求める。低い物の陰は 35%、壁の向こうは 100%（高い音を削り、大きさ 0.7 倍）。`SoundMuffleSystem`（追いかけっこだけ）→ `SoundComponent::muffles` → `SoundSystem` → `core/sound/MuffleFilter.h`。**耳での確認はまだ**。残り : 音が、角を回り込んだ方から聞こえるようにする
- [x] 赤い塔のてっぺんの大きな鐘（2026-12-29、利用者の依頼）: 石を当てると、屋根の見張り 3 体が持ち場を離れずに塔の上を向く。巡回 5 体は塔の下へ集まる。鐘専用の処理は無く、「音を出す」と「音の方を調べる」の組み合わせ。鐘ごとの違いは `BellComponent` の大きさと届く距離だけ。見張りが物音で持ち場を離れるのをやめた
- [x] 負けたときの見せ直しを、捕まえた・撃ち倒した当人が、自分で気づいた瞬間だけにした（2026-12-29、利用者の指摘）: 記録が全体で 1 つで、後から気づいたロボットや、知らされただけのロボットに上書きされていた。ロボットごとに覚える（`ChaseRunComponent::notices`）。落ちて倒れたときは見せ直さない
- [x] 鐘が鳴っていると分かる演出（2026-12-29、利用者の依頼）: 深い鐘の音（路地 196Hz・塔 98Hz と、どこでも届く低い響き）が、揺れに合わせて 3 回鳴る。鳴るたびに鐘が光り、金色の輪が広がり、届くと視界がふるえて画面のふちが光る。時刻は `BellWave.h` にまとめてそろえる。敵に聞こえる距離は変えていない。**音は耳での確認がまだ**
- [x] 光っている物の、まわりへにじむ光（2026-12-29、利用者の依頼）: `HaloComponent`（両端・色・幅・明るさ・ゆらぎ）を付けると `HaloRenderSystem` が描く。棒にも点にもなり、物の後ろでは隠れる。いま使っている物 : 赤いセンサー・床のスイッチ・門番の詰め所の灯・鐘。ステージに置くだけなら `Layout::lights`。残り : ロボットの灯のにじみ（`RobotLightSystem`、画面に重ねる古い描き方）も、これに寄せられる
- [x] パチンコの石が手元まで戻ってくるのを直した（2026-12-29、利用者の指摘）: 鐘に当たると勢いの 25% で、落ちずにまっすぐ戻っていた。壁からも手元より後ろまで跳ね返っていた。当たった石は重さで落ち、壁の近くに残る（`throwing::drop_after_hit`）
- [x] 倒れた仲間に気づいたロボットが「おい！ 仲間がやられた！」と言う（2026-12-29、利用者の指摘）: 前は、物音のときと同じ「なんだ？」だった
- [ ] ほかの検証ステージの床の当たりは 1 辺 1000m の箱で、接地の判定が場所によって外れる（追いかけっこだけ 80m にして直した）
- [x] 広いステージ `enemy_ai_test_large`・ビルの外壁テクスチャ・仮サウンド・PortAudio の自前 3D（方向＋距離）
- [x] **今の develop へ取り込み**（2026-11-11、ブランチ `feature/enemy-ai-navmesh-port`）: 上の navmesh 以降（07-06〜08-02）は `feature/enemy-ai-navmesh` で作っていた。今の作りに合わせて変えた所 : 捕まった・やられたときの瞬間移動は PhysicsManager に窓口を足さず `RigidBody::set_world_transform`（シーンの `teleport_player`）、システムはコンストラクタで物理・時間を受け取る（ジェットの燃料は `FpsPlayerControlSystem` の 3 つ目の引数の TimeManager）、モデルはハンドル、位置のある音は `Scene::resolve`、スクショは GameMain の imgui の窓をやめて `dev/DevTools` の F11 だけ、Recast & Detour は git の管理外のまま `tools/x64-deps/README.md` の ④・ライセンスの表示を足した。ビルの拡大のため `TransformComponent` に `scale` を足した（RenderSystem が掛ける）
- [ ] 実機で挙動確認・パラメータ調整（落下の安全/致死速度、傘の所持数、対空の配置・画角、移動速度/視界角/awareness の増減/捜索時間）。取り込みの後、手で遊んでの確かめ（操作・音の左右と距離）はまだ
- [ ] 滞空タイプ（飛行ドローン＝空中に居る敵）。navmesh の外を動くので追跡の作り直しが要る
- [ ] 失敗が世界に刻まれる（doc 6章）: やり直しで敵が増える（上限付き・「強さゼロでもクリア可能」を守る）
- [ ] 資源2系統（doc 7章）: 強化資源（敵ドロップ）と消費アイテムの補給。現状 傘だけが所持数制で、花火・煙玉は無制限
- [ ] 残りの消費アイテム（doc 3章）: 風船（上がる）・フリーズ（止める）。本編の ECS の風船（BalloonSystem・BalloonHoldSystem）を検証シーンでも使えるか見る
- [ ] 検証シーンの物体を `Entity*` で持っている（`enemies_`・`player_` など）。CLAUDE.md の決まり（ほかの Entity は `EntityId` で持つ）に寄せる
- [x] 検証シーンが複製したモデル・シェーダー（clone_model・clone_shader）を片付けず、入るたびに約 100 ずつ溜まっていた（元のブランチから）。シーンを壊すときに解放する（`GraphicsManager::release_model`・`get_shader_handle_of` を足した。2026-11-11）
- [ ] PhysicsTestScene も clone_model したモデルを解放していない（release_model で直せる）

## blue-sky 64bit 化（x64 ポート）— NPR リアルタイム統合の前提

ONNX Runtime + DirectML（NPR を実機リアルタイム実行する経路）は **x64 公式バイナリのみ**。
だが現状エンジンは **Win32(x86) 専用**（sln で x64→Win32 にされ、依存 lib も x86 のみ）。
よって「64bit 化 → その上に ORT+DirectML」の順。作業ブランチ `feature/x64-port`。

方針: **VR(Oculus) は一旦外す**（コンパイルスイッチで無効化。ベンダー依存を1つ減らす）。

### 依存ライブラリの x64 化（source/lib/x64 へ配置）
- [x] Bullet・libogg / libvorbis / libvorbisfile・PortAudio・boost（1.90）・FBX SDK（libfbxsdk / zlib / libxml2）・Recast / Detour・ONNX Runtime : source/lib/x64/debug にある（2026-11-10 に確認。x64 Debug でビルドと全シーンの起動ができている）
- [x] imgui・libremidi / msdfgen / freetype : ソースから x64 でビルドしている
- [x] Effects11 : 不要になった（1bba4f84 で自前の実装に置き換えた）
- [x] lua — x64 版が既存（`lib/x64/common/lua.lib`）
- [~] Oculus LibOVR — VR を外すので不要化

### エンジン側
- [x] x64 ビルド構成の調査: blue-sky/exe/test は既に x64→x64 マッピング済み。common/game/win は vcxproj に x64 構成あり（ExternalIncludePath も4構成OK）。freetype/msdfgen は x64 構成なし
- [x] sln マッピング修正: common/game/win を x64→x64 + Build.0 に（Python で該当3 GUID のみ書換）
- [x] common / game / win を x64 で個別ビルド成功（SolutionDir 明示。単体ビルドは SolutionDir 未定義で ExternalIncludePath が壊れる点に注意）
- [x] **blue-sky 本体ソースの x64 コンパイルがクリーン（0 error、164MB の blue-sky.lib 生成）**＝コードは概ね 64bit クリーン（uint_t typedef のおかげ）。BuildProjectReferences=false で検証
- [x] freetype / msdfgen の vcxproj に x64 構成を追加（Win32 ブロックを複製）→ sln マッピングも x64 に。x64 ビルド成功（freetype.lib / msdfgen.lib）
- [x] 全プロジェクト(common/game/win/blue-sky/exe/test)の x64 ItemDefinitionGroup を Win32 と同期（自動生成された x64 IDG が空/最小で RuntimeLibrary 未設定→ /MD 既定になり LNK2038 不一致。Win32 の中身をコピーして解消）
- [x] x64 リンク試行で punch-list 取得: **コンパイルは全proj 0エラー**。リンクは LNK2038=0、残るは LNK1104(lib が開けない)のみ＝**third-party x64 lib 不足だけが課題**。リンカは最初の不足libで止まるので芋づる式に出る（まず LibOVR / libxml2-mt）
- [x] Oculus(VR) を一旦無効化: `OculusRift.cpp` を `#ifdef OCULUS_RIFT_ENABLED` で囲み未定義時はスタブ（ovr_呼び出し無し）/ `lib.cpp` の LibOVR pragma 無効化。結果 x64 で 0コンパイルエラー・未解決0・LibOVR参照0
- [x] x64 ライブラリ検索パスは設定済みと判明: `lib\$(PlatformShortName)\$(Configuration)` = x64では `lib\x64\Debug`（vcxproj修正不要）。**`source/lib/x64/Debug` と `Release` に x64 lib を置くだけ**
- [x] exe/test の x64 PropertyGroup に **LibraryPath が無かった**のを追加（VC++ Directories は IDG 同期対象外だった。これが「lib\x64\Debug を検索せず全 third-party lib が開けない」真因）。lib 検索パスは `lib\$(PlatformShortName)\$(Configuration)` = `lib\x64\Debug`
- [x] test/lib.cpp にも LibOVR pragma があったので無効化（source/lib.cpp と別ファイル。見落としていた）
- [x] FBX SDK 2020.3.9(VS2022) インストール → x64 lib(`libfbxsdk-mt`/`libxml2-mt`/`zlib-mt`)+`libfbxsdk.dll` を `source/lib/x64/{debug,release}` にコピー。**FBX リンク解決**（注: 2020.3.9 は x86 lib 非同梱。ヘッダは 2020.2 のままだが x64 リンクは通った。lib バイナリは gitignore 済）
- [x] OSS lib の x64 ビルド＆配置（VS同梱 cmake、静的CRT /MTd・/MT、生成名をlib.cpp期待名へリネーム。cmake新しすぎ対策で `-DCMAKE_POLICY_VERSION_MINIMUM=3.5` 必須）:
  - [x] libogg 1.3.5 → `libogg.lib`
  - [x] libvorbis 1.3.7 → `libvorbis_static.lib` / `libvorbisfile_static.lib`（OGG_INCLUDE_DIR/OGG_LIBRARY 指定）
  - [x] Bullet 3.25（USE_MSVC_RUNTIME_LIBRARY_DLL=OFF）→ `BulletCollision/Dynamics/LinearMath_vs2010_debug.lib`（Release は `_vs2010`）
  - [x] PortAudio v19.7.0（PA_DLL_LINK_WITH_STATIC_RUNTIME=ON）→ `portaudio_static.lib`
  - 作業ディレクトリ: scratchpad/osslibs
- [x] **boost を 1.90 へ更新**（ユーザー判断 B）の lib ビルド完了: D:\osslibs\boost_1_90_0 ソースから **自作 CMakeLists**（D:\osslibs\boostbuild、署名済み cmake/MSBuild）で filesystem/chrono/timer/regex/atomic を x64 静的(/MTd・/MT)ビルド。生成: D:\osslibs\boostbuild\build\{Debug,Release}\boost_*.lib
  - **重要な環境制約**: b2.exe は自前ビルド未署名 exe → **Device Guard がブロック**して実行不可。boost 公式 .7z ソースは CMakeLists 非同梱、prebuilt .exe は 7z 展開不可。→ 自作 CMake が唯一通った道（cl/link は署名済みで実行可）
  - filesystem は `std::atomic_ref` 使用のため **C++20 必須**（CMAKE_CXX_STANDARD 20）
  - boost 1.90 では system / regex は概ねヘッダオンリー（regex src は posix ラッパのみ）
- [x] **boost ヘッダ 1.75→1.90 差し替え**（`source/lib/include/boost`、git追跡 約15,000ファイルの巨大diff）→ blue-sky 再コンパイルで API 差異を確認・修正。**差異は軽微**:
  - `App.h`: `<functional>`/`<unordered_map>` を直接 include（boost 1.75 の推移的 include に依存していた箇所）
  - `FbxFileLoader.cpp` / `FbxConverterMain.cpp`: 廃止された `boost/filesystem/convenience.hpp` → `boost/filesystem.hpp`
  - 自動リンク名 = `libboost_<lib>-vc143-mt-sgd-x64-1_90.lib`（VS18→vc143 タグ）。ビルドした boost lib をこの名にリネーム配置
- [x] Effects11(FX11) を x64 ビルド → `effects11d.lib`/`effects11.lib`
- [x] portaudio を `PA_USE_WDMKS=OFF` で再ビルド（KSDATAFORMAT_SUBTYPE_MIDI 重複定義 LNK2005 回避）
- [x] **CRT 不一致の解消**: 既存 x64 `lua.lib`(common) が /MD でビルドされ `__imp_` CRT 参照→未解決。**Lua 5.4.3**(ヘッダが5.4.3。CLAUDE.mdの5.3.4は古い)を静的CRT(/MTd・/MT)で再ビルドし `lib/x64/{debug,release}` に配置。ogg/vorbis も CMP0091=NEW で /MT 再ビルド
- [x] **x64 で blue-sky.lib / exe / test がビルド成功（0エラー）**。`blue-sky-exe.exe` は x64(AMD64) 33MB。実行時用に `libfbxsdk.dll`(x64) を `.build/x64/Debug` へ配置
- [x] **boost ヘッダを git 管理外に変更**（一貫性回復＋肥大化解消）: 従来 boost ヘッダ(約14,694ファイル)を追跡していたが、lib バイナリは非追跡で「ヘッダだけ追跡しても clone でビルド不可」＝非対称だった。`.gitignore` に `/source/lib/include/boost/` を追加し `git rm -r --cached` で追跡解除（ファイルは残置）。再現手順を **`tools/x64-deps/`（README + build_oss_libs.sh）** に整備
- [x] **x64 exe 起動確認（実機・成功）**。Device Guard 通過、起動OK。
  - 起動時に PortAudio エラー（`Pa_OpenStream`：Incompatible host API specific stream info）が出たが、これは x64 化の副作用ではなく `SoundEngine.cpp` の WASAPI コードの潜在バグ（`Pa_GetDefaultOutputDevice()`＝既定ホストAPI(MME/DS)のデバイスに WASAPI 用ストリーム情報を渡していた）。**WASAPI ホストAPI の既定出力デバイスを明示取得**するよう修正して解決（要コミット、SoundEngine.cpp はユーザーWIP）。
## ② NPR リアルタイム統合（ONNX Runtime + DirectML）  ブランチ: feature/neural-npr-engine-integration

- [x] Phase1: ONNX Runtime DirectML 1.24.4 + DirectML 1.15.4 を NuGet から取得（展開のみ＝Device Guard 安全）。headers→`lib/include/onnxruntime`(非追跡), `onnxruntime.lib`→`lib/x64`, dll(onnxruntime/providers_shared/DirectML)→`lib/x64`＋exe出力先。手順は `tools/x64-deps/README ③`
- [x] Phase2: ORT+DirectML スモークテスト（`source/test/graphics/NeuralNprTest.cpp`）成功。**starry_boil_small.onnx を DirectML でロード・推論できることを実機確認。256x256 で 2.89ms/frame=346fps**（CPU往復込み）。`test/lib.cpp` に onnxruntime.lib pragma 追加
- [~] Phase3: 推論ラッパクラス化 → ポストエフェクト経路に差し込み。
  - [x] `core::graphics::NeuralStylizer` 実装＆コミット済（53a7b15e）
  - [x] 段階1: `DebugScene` に NeuralStylizer メンバ＋モデルロード(失敗時安全に無効化)＋imgui トグル `neural_npr_enabled_`。モデルは `media/neural/starry_boil_small.onnx`(gitignore)。**実機でモデルロード成功確認**（トグル表示）。トグルはまだ動作なし（段階2で実装）
    - ⚠️ **教訓**: starry_boil_small.onnx は**外部データ形式**で重みが別ファイル `starry_boil_small.onnx.data`(6.7MB) にある。ORT は `.onnx` と同じディレクトリに `.onnx.data` が無いと `file_size` 系の `std::filesystem::filesystem_error` を投げる。`.onnx` だけでなく `.data` も配置すること（`*.onnx.data` も gitignore 済み）
  - [x] 段階2(CPU方式): `DebugScene::render` で neural 有効時に ①`render_result_texture_` を staging 読み戻し(`read_texture_2d_to_rgba8` ヘルパ) ②RGBA8→NCHW float[0,1]＋フレーム毎ノイズ(空間白色+時間EMA平滑→std≈1正規化) ③`stylize()` ④NCHW→RGBA8→`direct_3d_11::Texture` へ UpdateSubresource→`render_post_effect` で表示。**実機でスタイル化＋ボイリング動作確認**。ノイズ平滑は `neural_noise_temporal_`(0.35)
    - ⚠️ **fps 60→6 に急落**（CPU 往復のコスト顕在化、予定どおり）。内訳推定: GPU→CPU 読み戻しの同期待ち＋フル解像度推論＋毎フレ全画素の CPU 処理(normal_distribution ノイズ生成・RGBA8↔NCHW 変換)
- [x] Phase4(高速化B): **処理解像度を下げる**（長辺 `neural_proc_long_side_`、16の倍数にスナップ、imgui スライダ）。推論は小解像度・表示は GPU が拡大。推論を try/catch で保護。**6→16fps**（デバッガ有無は無関係）。スライダ `proc res` / `boil`
    - 📌 **判明: 残るボトルネックは「フル解像度の GPU→CPU 読み戻し(`Map` 同期待ち)」**。proc res を下げても読み戻しは常にフル解像度なので頭打ち → Phase5(C) で解決すべき部分。
    - 📌 **DirectML の `_com_error` は無害な first-chance 例外**（初回グラフコンパイル時に D3D12 内部で投げて自分で握りつぶす。スモークテストは全解像度で成功、推論は毎フレーム成功＝catch 未発動を実機ログで確認）。デバッガ下でのみ「投げられた瞬間」が見えるだけ。デバッグなし実行 or 例外設定で非表示にできる。
- [x] **計測で高速化の本丸を特定**（imgui に ms 表示を実装）。proc1080 の内訳: read 1.8 / pre 27.9 / infer 29.5 / post 8.2。
    - 📌 **読み戻しは 1.8ms = ボトルネックではない** → 当初想定の C(GPU直結/非同期読み戻し)は**不要**と確定（measure-first で無駄打ち回避）。infer はモデル計算コストで GPU 直結でも縮まない。
- [x] Phase5(高速化・実施分): **ノイズ生成を高速化**（事前計算 N(0,1) テーブル＋1パス＋固定スケール。`normal_distribution` 毎画素呼び＋正規化2パスを廃止）。**pre 27.9→4.4ms**。既定 proc res を 768 に（画質≈1080・速度2倍の "ひざ"）。**768 で 33fps**（read1.6/pre4.4/infer21.6/post4.3）、1080 で 21fps
- [x] **Phase6(高速化・fp16): モデルを fp16 化**（`tools/npr_offline/to_fp16.py`、入出力 fp32 維持＝C++無改修・モデル差し替えのみ。重みインライン化で `.data` 不要、3.5MB）。**実機 infer 21.6→6.5ms（約3.3倍速）/ 768 で 33→57fps**（ほぼ60fps！）。画質ほぼ同等。imgui `fp16 (off=fp32)` トグルで切替（変化時のみ再ロード）。既定 fp16
    - 📌 fp16 で infer が小さくなり、now のボトルネックは **CPU オーバーヘッド(read+pre+post=10.3ms > infer 6.5ms)** に逆転。さらに速くするなら pre/post 最適化 or 完全 GPU 化が今度こそ効く（ただし 57fps で十分実用）
- [ ] Phase7(任意・伸び小): pre/post の CPU パスを SIMD/並列化 or 完全 GPU 化。infer が小さくなった今は overhead 削減が効く（57fps→さらに上）
- [x] **Phase8(色保持 HLSL化＋うねり解消)**: オフライン `recolor_lab` を HLSL 移植（`post_effect/recolor.hlsl`＋`RecolorShader`、Lab で L=暗化制限・a控えめ・b青増幅/黄カット、t0=ニューラル出力/t1=元シーン）。imgui トグル `color preserve`＋`blue`/`dark clip`。**手描きシェーダの二重掛けも解消**: neural 表示時のみ post-effect を recolor(色保持) or default(素通し)に一時差し替え→描画後 restore（非NPRシーンに影響させない）。既定値は blue=3/yellow=0/a=0.5/dark=60
- [x] **CityGenerator クラッシュ修正**（NPR とは別件・既存バグ）: `road_node_list_`(vector<unique_ptr<RoadNode>>) の一括破棄で `~RoadNode`→`unlink()`が解放済み隣接を触る use-after-free。`~CityGenerator()` で破棄前に全ノードのリンクを null 化して回避。シーン遷移クラッシュ解消

### その後（②）
- [ ] ONNX Runtime + DirectML を導入し、`starry_boil_small.onnx` をポストエフェクトとして実機推論
- [ ] 色保持(recolor_lab)を HLSL 後処理で実装、フレーム毎ノイズ供給

---

## 完了済み

- [x] blue_sky / core レイヤー分析を実施
- [x] core が必要とする CB (ObjectCB, BoneCB) を core 層に移動
- [x] ゲーム固有コンポーネント (FpsPlayer 等) を blue_sky に移動
- [x] UI ウィジェット群を core 層に移動
- [x] BaseShader → GameMain 依存を解消 (core::Service 経由に変更)
- [x] ParticleRenderSystem → blue_sky 依存を解消 (シェーダーをコンストラクタ注入)

---

## Neural NPR オフライン検証 (エピックB / 段階0a)

実機統合前に「シンプルなレンダ結果を NPR 調へ変換したとき、時間的にちらつかず成立するか」を
オフラインで検証する。Asana エピックB。ブランチ `feature/neural-npr-offline-validation`。

### 完了
- [x] エンジン側フレームダンパー実装 (`source/Scene/DebugScene.cpp` の `dump_texture_2d_to_png` + imgui パネル、`dump/color_%04d.png`)
- [x] Python 検証ハーネス `tools/npr_offline/` 実装 (run_eval / io_utils / temporal / stylizers)
- [x] 隔離環境を uv で構築 (Python 3.12 venv、torch 2.11+cu128、RTX 5070 Ti / CUDA 認識OK)
- [x] スタイライザ: classic(セル調) / neural(VGG Gatys) / pencil(古典・ドッジ+XDoG) を実装
- [x] 評価実行・結果取得 (120フレーム、source/dump):
  - 安定化(reproject+EMA)は全スタイルで約40〜65%の時間誤差削減を確認
  - 鉛筆(pencil古典)が最も時間安定 (naive 0.0054)、neural系は素のちらつきが大きい (0.06〜0.09)
  - 参照画像版: 鉛筆=黒鉛デッサン(carmiencke) naive0.032→stable0.012(63%)、ペン画=Van Gogh葦ペン naive0.079→stable0.029(63%)
- [x] 成果のコミット完了:
  - フレームダンパー (DebugScene) = `c6ba6e56`（BGM 変更とは分離してコミット）
  - ハーネス一式 + CLAUDE.md 新規(MSBuild を vswhere でポータブル化) + todo/lessons/.gitignore = `6d580d90`

### ★方針転換と最終確定（2026-06）
**美的目標が反転した**: 当初は「ちらつきを消す（時間安定）」前提だったが、ユーザー判断で目標は
**手描きアニメの「ボイリング」＝画面全体が毎フレーム少し揺れる手描きの生命感**だと確定。
ただし「ノイズ（粒状チラつき）」は不可で、「落ち着き＋なめらかな微動」が正解。

確定までの探索（すべて brush_starry_night / sw=1e11 / 120f / 384px、目視で判断）:
- ちらつきの正体は2成分: ①各フレーム独立最適化のチラつき(boil=0でも残る粒状ノイズ) ②boil(初期値への白色ノイズ)。①は安定化でしか消えない。
- boil(白色ノイズ初期値)・極弱boilまで: どれも「粒状ノイズ」で不採用。質が手描きの揺れと違う。
- post-boil(安定化後ワープ)・輪郭マスク合成: いずれも方向違い/ノイズ過多で不採用。
- 残像問題: 安定化(warp+EMA, α高)で「画面が大きく変わる所に残像」。犯人はboilでなくwarp(新出領域で前フレームを引きずる)。`--warp-reject`(warp前後の食い違いが大きい画素を安定化から除外し今フレームで描き直す)+`--occ-feather`で解消。reject系のαソフト減衰/崖型はいずれも「部分的に動きすぎ」で不採用、warp-rejectのハードカット(boil=0前提)が正解。
- **コヒーレント・ボイリング(`--coherent-boil`)が答え**: 最適化初期値に「空間/時間的になめらかな揺れ場」を注入。白色ノイズと違い筆致のかたまりがゆっくりウネる。時間的になめらかなのでwarpが追従でき、安定化を生き延びつつ残像にならない。

**確定設定（brush_starry_night, 出力 `out_coh_wr0.07`）**:
`--style-weight 1e11 --flow gbuffer --alpha 0.9 --warp-reject 0.07 --occ-feather 15 --coherent-boil 0.06 --coherent-space 3 --coherent-time 2`（boil=0）
（warp-reject は 0.15→0.07 に強化して残像をさらに削減。0.05まで試したが 0.07 が残像消去と自然さのバランス最良）

- [ ] 残タスク: ①他スタイルでも確認(スタイルは将来オリジナルに差し替える前提) ②この成果のコミット(TortoiseGit) ③実機(リアルタイム)統合の検討。なお味系パラメータ(style/content/tv/coherent/steps)はリアルタイム速度に無関係(順伝播ネット化で最適化ループが消えるため)。リアルタイムで効くのは解像度/ネット本体/フロー源(gbufferで対処済)。

### フェーズ1（リアルタイム化＝順伝播ネット）試行と中断（2026-06-21）
**目的**: Gatys最適化(1フレーム数秒)を順伝播ネット(forward一発)に置換しリアルタイム化。新規コード:
`transformer_net.py`(Johnson系 encoder-decoder+残差), `train_feedforward.py`(VGG知覚損失で学習・早期終了・ONNX書出), `infer_feedforward.py`(推論・速度計測)。学習データはCOCO val2017(5000枚, `data/`=gitignore)。モデルは`models/`(gitignore)。
- **速度は完全クリア**: 720x405で約8ms/frame=**122fps**(RTX 5070 Ti)。リアルタイム余裕。容量増(残差5→8)でも9.4ms。
- **重要な学び**:
  - Gatysの重み比(style/content=1e11/1)は順伝播ネットに通用しない。Gatysは「content画像から最適化開始」で形をタダで得るが、順伝播はゼロから生成するためcontentをずっと強く効かせる必要(正規化Gram使用で style 1e10だとstyle項がcontentの約2000倍支配)。
  - content層は浅いrelu2_2("8")が細部保持に有利(conv4_2は構図のみ)。
  - **データ多様性が必須**: ダンプ120枚(似たフレーム)だと「入力無視で一定テクスチャを出す」過学習に陥り内容が出ない。COCOで解消。
  - 512px学習は num_workers=0 だとデータ読込ボトルネックで1epoch>2.5h(事実上停止)。`--workers`並列化で384px=150s/epochに正常化。
- **中断理由(ユーザー判断「全然だめ」)**: weight(1e5〜1e7収束)・容量(残差5/8)・解像度(256/384)のどのレバーでも、**Gatysの「渦巻く方向性の筆致」は出ず「点/星が散る質感」止まり**。これは「Gram統計を順伝播で学ぶ」方式の構造的限界(Gramは特徴の共起は測るが並び/方向は測らない)。
- **次にやるなら③ GAN**: 識別器に「本物のスタイルらしさ(渦構造)」を判定させる。推論速度は据置(生成器のみ)だが学習実装が重い。今回は未着手で保留。
- 暫定ベストモデル(渦は出ないが content保持+画風+122fps): `models/coco_sw3e6_conv.pth`(style3e6,relu2_2,5block,収束)。
- 新規 .py 群(transformer_net/train_feedforward/infer_feedforward)と tools/npr_offline/.gitignore は**未コミット**。
- [x] (旧探索の記録) warm-start=ボケ不採用 / temporal-loss(`--temporal-weight`)=固まり不採用 / tv正則化(`--tv-weight`)=高sw崩壊対策で実装済(今回は不使用)。詳細は上記。
- [x] (案B/段階0b) エンジンのモーションベクトルで warp 正確化 — **実装完了・データ取得済・確定設定で使用中**。
  - 当初の背景: temporal-loss(tw2000)で warp が「動くべき部分が固まる」破綻。原因は推定フロー(Farneback)の誤り→エンジンの正確なモーションベクトルで根治。最終的にこの gbuffer フローが安定化(warp-reject)の基盤になった。
  - エンジン側実装(blue-sky.lib/exe ビルド通過):
    - 定数バッファ末尾追記: ObjectCB に `prev_world`、FrameCB に `prev_view`/`prev_projection`（HLSL `common_cbuffer.hlsl` も）。既存オフセット不変。
    - 前フレーム行列の保持: `ActiveObject::update_render_data`(prev_world)、`DebugScene::render`(prev_view/projection)。初回は cur=prev で速度0。
    - 速度パス: `media/shader/main.fx` に technique `velocity`(VS が現/前クリップ位置→PS が NDC 速度を RG 出力)、`common_state.hlsl` に `VelocityDepth`(LESS_EQUAL/書込なし=シーン深度再利用)。`VelocityShader.h` 新規、`setup_default_shaders` で登録。`GraphicsManager::render_active_objects_velocity()`。
    - ダンプ: `DebugScene` の imgui「Dump depth + camera (G-buffer)」ON で、`dump/motion_%04d.raw`(RG float32, NDC速度) を出力。MSAA 可(色フォーマットなので resolve)。深度+カメラ(`depth_*.raw`/`cam_*.txt`)も併記ダンプ(再投影クロスチェック用、MSAA 切れば有効)。
    - 制約: 静的メッシュ(入力レイアウト"main")のみ。スキンメッシュ未対応(このシーンは静的なので可)。
  - ハーネス側実装: `gbuffer.py`(motion_raw→cur→prev 画素フロー+遮蔽マスク, `feather`対応)、`temporal.py` に `temporal_errors_pre`/`stabilize_pre`(`reject_sigma`/`reject_power`/`warp_reject`/`post_boil`/`coherent_boil_fields`)、`run_eval.py` に `--flow gbuffer`/`--warp-reject`/`--occ-feather`/`--coherent-boil`等。
  - データ取得済（カメラ前進ダンプ source/dump、color/motion/depth/cam 各120）。確定設定で gbuffer フロー使用中。
- [ ] (将来案④) 作例ベースのペア学習 (diffusion 教師/手描き作例) — Asana エピックB に起票済み

### フェーズ2（リアルタイム・ボイリング達成＝確率的ネット）（2026-06-28〜29）
**フェーズ1の「渦が出ない／ボイリングが出ない」を、確率的ネットで突破。リアルタイムで手描きの揺れを実現。**
探索順（ユーザー指示 3→2→1）と結論は `lessons.md`「リアルタイム・ボイリング」節に集約。要点:
- **決定論順伝播ネットは原理的にボイリング不可**（同入力→同出力）。入力への加算ノイズ＝ノイズが乗る／微小ワープ＝絵が泳ぐ、で両方却下。
- **容量↑（5/32→8/48）は筆致をほぼ変えない**（Gram の壁）。速度半減（121→52fps）だけ。→ 小容量採用。
- **Gatys はリアルタイム不可**（最速5.5fps）。ただし jitter init（style_scale 1.5, boil 0.15〜0.3）で**ボイリングの正解見本**を確定。
- **確率的ネットで達成**: `transformer_net_stochastic.py`（残差特徴へ StyleGAN 流ノイズ注入）＋ `train_stochastic.py`（mode-seeking 多様性損失、**多様性は浅層 relu1_1 で測る**＝構造を壊さない、content_weight 10）。推論 `infer_stochastic.py`（空間白色・時間平滑ノイズ）。**107fps(5/32) でボイリング＋内容保持**。
- **色保持**（`recolor_lab`）: Gram の全パレット混入（黒塊/黄/肌色）を後処理で除去。輝度転写＋Lab b 軸の青方向だけ増幅。確定 blue=3.0 yellow=0 a=0.5 dark=60。
- 採用モデル: `models/starry_boil_small.pth/.onnx`（5/32, 107fps）。big(8/48)は筆致の向きが少し複雑だが差は小、small 許容。
- **残**: ①別スタイルでの確認（次にやる。スタイルは将来オリジナルへ差し替え前提） ②実機統合（ONNX Runtime + DirectML、色保持は後処理/HLSL）。
- 新規/変更ファイル（このフェーズ）: `transformer_net_stochastic.py` `train_stochastic.py` `infer_stochastic.py` `probe_*.py`、`infer_feedforward.py`(coherent_noise/boil/warp 追加)。検証成果は `out.old/` へ退避（gitignore）。

### 補足（このセッションの状態）
- 作業ブランチ: `feature/neural-npr-offline-validation`（develop 未マージ）。マージは `--no-ff`、マージ後にブランチ削除。
- 作業ツリーに残るのはユーザーの変更のみ（`media` / `source/Scene/DebugScene.cpp` の BGM 残り / `source/core/sound/PortAudio/SoundEngine.cpp`、未追跡の `doc/*.md`・`devlog/*.png` 等）。私のタスク対象外。
- Git コミット運用: ユーザーが TortoiseGit で実行。Claude は `TortoiseGitProc.exe /command:commit /logmsgfile:<txt>` でメッセージ設定済みダイアログを出すまで（詳細は user スコープ `~/.claude/CLAUDE.md`）。
- 保留: `asana-experimental` MCP の OAuth 認証（再起動 + /mcp）。

---

## 重要度: 高 / バグリスク・アーキテクチャ違反

### ~~Shader.h が Direct3D11 ConstantBuffer を直接参照~~ [完了]
- [x] 対応済み — 抽象 ConstantBuffer に update() 追加、DynamicSlotConstantBuffer 新設、ファクトリ経由に切り替え

### ~~テクスチャアンロード後の dangling pointer~~ [完了]
- [x] 対応済み（979b2c32）— 紙テクスチャを ResourceManager のハンドルで持ち、bind_paper_texture は resolve して無ければ使わない

### ~~ウィンドウリサイズ時に RenderTargetTexture が再作成されない~~ [完了]
- [x] 対応済み — 遅延再作成 (Lazy Resize) 方式で解決。画面サイズ依存 RTT は activate()/clear() 時にサイズ不一致を検出して自動再作成。固定サイズ RTT (シャドウマップ等) は対象外。

### ~~スカイボックスのテクスチャ名が汎用的すぎる~~ [完了]
- [x] 対応済み — Model::get_texture_resource_name で登録名を決め、SkyBox は "skybox/front" のように接頭辞を付ける（読み込み・set_sky_box のアンロードとも）

---

## 重要度: 中 / 設計改善・拡張性

- [ ] 設定ファイルの形式（2026-11-10 検討）: 今の「キー 値」形式のままにする。UI のテーマ・キーの複数割り当て・セーブデータなど、まとまったデータを扱い始めるときに TOML（toml++）を入れ、新しいデータから使う
- [x] 次の段階の課題 D1〜D5（doc/設計上の問題の洗い出し.md の 6 章）: D1 ゲームの物体を ECS に寄せる（完了。ActiveObject の継承は無い）・D3 描画の窓口（完了）・D4 ハンドル（完了。モデル・テクスチャ・音・Entity の参照に続き、2026-11-11 に残っていた生ポインタのメンバ 52 件を分け、44 件と見つかった容器などをハンドルにした。シェーダーのテクスチャは TextureSlot、シェーダーは ShaderHandle。残した 8 件と後続（Model のシェーダーの一覧）は doc/ECS移行計画.md の 4.1。a0e274c8・81283ce6・288a7686・4c99b299・19628109）・D5 本編のテスト（テスト 320 → 535 件。プレイヤー・敵・風船・スイッチ・ステージの読み込みにテストと開発用の確かめの手段ができた）・D2 GameMain の分割（完了。2026-11-10 に保留、2026-11-11 に利用者の決定で再開。下の行）。後続 : プレイヤーの行動の部品からの切り出しの続き、敵の Perception・Alert・PatrolSystem への寄せ、ステージ形式の段階 6（intro・outro の TOML 化は 2026-11-11 に完了）
  - [x] D2「GameMain が何でも持っている」完了（2026-11-11、doc/GameMainの分割.md の 5 章）: GameMain は窓口のまま、中の手順を部品に移した。DevOptions（開発用の環境変数を起動時に 1 回読む。ba86aa83）・SceneStack（シーンの積み下ろしと切り替えの要求。偽のシーンでテスト。62b88cf5）・ScriptBindings（Lua の関数。58a41c34）・DevTools と DebugConsole（開発用の機能と imgui の窓。d758043c）。シーンの近道・切り替えの要求の出し方・Lua の関数・環境変数の名前は変えていない。GameMain.cpp 1638 → 925 行。テスト 585 → 613 件。変える前の exe と経過時間を固定して撮り比べ、全シーン・7 ステージ・シーンを順に替える確かめ・本編の開発用の確かめが同じ。残り : F1 のコンソール・シーンの一覧は手で開いていない。設定と表示（設定ファイルの整理・テーマ・表示の変更）は GameMain に残した
  - [x] ハンドルの作り替え 完了（2026-11-11、doc/ハンドルの設計.md の 5 章）: 計測を足す（ベンチマーク test/ui/ResourceHandleBenchmarkTest.cpp・BLUE_SKY_DEBUG_FRAME_TIME。955a8cb8）→ 解放と差し替えをフレームの終わりとシーンの切り替えにまとめる（flush_releases。788a9551）→ Handle（ResourceManager だけ）と WeakHandle（8 バイト）に作り替え（88b378de）→ 描く流れは描く対象のモデルを 1 フレームに 1 回だけ引く（79c3bc70）。引く手間は Release 5〜12 ns → 0.4〜1.3 ns・Debug 106〜120 ns → 2.5〜4.0 ns、本編のフレームの仕事の時間は Release −3〜5%・Debug −8〜9%。テスト 553 → 564 件。全シーンと 7 ステージ・シーンを順に替える確かめ・開発用の確かめで変える前と比べ、揺れの幅に収まる。Handle の数はシーンを片付けた後に debug_log に出る
  - [x] 1 万を超える物体でのフレームの時間を測った（2026-11-11、doc/ECS移行計画.md の 6.7）: 物体を大量に出す BLUE_SKY_DEBUG_SPAWN_OBJECTS="数[,static|medal|balloon]"（12440399）・段階ごとの時間と描いた回数を出す BLUE_SKY_DEBUG_FRAME_STAGES="最初,最後"（ef783f6b。FRAME_TIME は present の時間も出す）。Release の 1 万個は static 12.1・medal 10.9・balloon 14.3 ms で 60 fps に収まり、3 万個は 32〜61 ms。Debug の 1 万個は 138〜233 ms。直したもの : 作るときの O(n²)（原点に重ねて剛体を作っていた。1 万個 6,981 → 49 ms、027cdf2f）・風船が毎フレーム乱数を作り直す（風船 1 万個の System 11.28 → 0.77 ms、1fdd800e）。重い所は 描く流れ（カリング無しで 1 物体 4 回、影 3 段 + 本体）・物理（動かない動く剛体が眠らない）・物体ごとの定数の更新。テスト 564 → 565 件。027cdf2f の後の本編のステージを前の exe と 2 回ずつ見比べ、揺れの幅を超える違いが無いことを確かめた（物体の一覧 16 ステージ・物体巡り・石投げは同じ。6.7 の追記）
  - [x] 1 万個の後続の C と A（2026-11-11、doc/ECS移行計画.md の 6.7「案 C・A をやった結果」）: C メダル・風船の剛体を作るときからキネマティックに（4045c63e。物理 Release 3 万個 medal 16.5 → 5.5 ms・balloon 19.5 → 9.1 ms。動く床・目標地点へ動く物は振る舞いが変わるので今のまま）→ A 視錐台カリングと影のカスケードごとのカリング（8f1888a2。モデルの頂点を囲む箱から球、線は線分の長さの余裕、スキンメッシュはカリングしない。どの段にも入らない物は定数も書かない）。Release の仕事の時間 : 1 万個 9.2〜14.1 → 3.9〜5.9 ms、3 万個 32〜60 → 9.9〜18.2 ms（static・medal は 3 万個でも 60 fps）。Debug の 1 万個 139〜231 → 51〜83 ms。描いた回数 1 万個 40,144 → 8,670。テスト 566 → 577 件。本編のステージを変える前の exe と 2 回ずつ見比べた
  - [x] 1 万個の後続の B インスタンシング（2026-11-11、doc/ECS移行計画.md の 6.7「案 B をやった結果」）: 同じモデルの物体を、本体・影の各段・線のすべてでまとめて 1 回で描く（物体ごとの定数の構造化バッファ ObjectInstanceBuffer・描く段ごとの並び ObjectRenderDataSystem::get_draw_list。スキンメッシュ・ボーンの定数を持つ物・まとめて描けないシェーダーのモデルは 1 個ずつ。まとめて描く物は定数バッファへの書き込みを後回し）。開発用 BLUE_SKY_DEBUG_FIXED_STEP_MSEC（経過時間を固定して 1 画素単位で撮り比べる）・BLUE_SKY_DEBUG_NO_INSTANCING（今までどおり 1 個ずつ描く）。96eb9535・58a7e4f7・7bfdd591・8dff46c0・4cfe6f73・72213b3f。描いた回数は物体の数によらず 121〜129 回（3 万個の風船で 30,979 → 129）。Release の仕事の時間 3 万個 10.4〜17.0 → 3.4〜8.3 ms（風船 3 万個も 60 fps）、Debug の 1 万個 50〜82 → 10〜27 ms。テスト 577 → 585 件。同じ exe のまとめる／まとめないを経過時間を固定して全ステージ・全シーンで撮り比べ、変える前の exe と振る舞い・画面を 2 回ずつ見比べた
  - [ ] 1 万個の後続の残り : 次の重い所は描く流れではなく、風船の System（Release 3 万個 3.5 ms・Debug 34 ms）・物理（2.9 ms・Debug 47 ms）・定数（world 行列とカリング。0.9 ms・Debug 11 ms）。E 物理の刻みの上限・眠っている剛体の AABB の作り直し（Bullet の m_forceUpdateAllAabbs）。影の段でスキンメッシュを探すために全部を回している分。D 並べ替えは B で要らなくなった。GPU の時間（タイムスタンプのクエリ）は未計測
  - [ ] ハンドルの後続 : Model のシェーダーの一覧・shadow_map_shader_ をハンドルにする（doc/ECS移行計画.md の 4.1 の残り）
  - [x] ECS 移行の段階 0「土台の修理」完了（2026-11-10、doc/ECS移行計画.md の 3 章）: destroy_entity がシステムの対象から外してコンポーネントも外す（794d545a）・is_alive / find( EntityId )（dc031ebf）・PhysicsSystem が対象から外れたとき・remove_system・clear で剛体を解放（16826f67。以前はシーンをまたいで物理の世界に溜まっていたのをテストで確かめた）・GameObject の ComponentMap を削除（f3a810ca）。テスト 339 件。残り: シーンをまたぐ確かめは単体テストだけ（実機でシーンを替えての確認はしていない）
  - [x] ECS 移行の H1「ハンドルの土台」完了（2026-11-10、doc/ECS移行計画.md の 3 章）: ResourceManager に replace（番号を変えずに中身を差し替え、古い中身を解放。102d2107）・モデル・メッシュ・テクスチャを GraphicsManager からハンドルで引ける（load_model_handle・resolve_model・replace_model など。4163ac1c）・音を SoundManager からハンドルで引け、同じ名前で別のファイル・reload・ステージの load_sound の replace は差し替え（476fe98d）。型の食い違いは、モデル・メッシュを core の型（core::graphics::Model / Mesh）で管理し、ハンドルも core の型にして解いた（core 層の ModelComponent が blue_sky 層を知らずに持てる。引く入口は core の GraphicsManager::resolve_model）。テスト 345 件。残り: 使う側の生ポインタ（ActiveObject の Model* など）は段階 1 以降で移す。GraphicsManager のハンドルの関数は偽物の GraphicsManager が無いので単体テストは ResourceManager の段まで（起動して確かめた）
  - [x] ECS 移行の段階 1「描画データをコンポーネントへ」完了（2026-11-10、doc/ECS移行計画.md の 3 章）: ObjectRenderComponent・AnimationComponent・ObjectRenderDataSystem を足した（6b0b526c、単体テスト 9 件）。ActiveObject が Entity を 1 つ持ち、モデル（ModelHandle）・定数バッファ・前フレームの world・AnimationPlayer を部品へ移した。GraphicsManager は ActiveObjectManager ではなく ObjectRenderDataSystem の描く対象を回す（0ca44ae3。ActiveObject・ActiveObjectManager への依存を外した）。描く順は作った順。テスト 354 件。画面の見比べ（1-1・1-2・2-1・0-0 の 60・120 フレーム目）は変える前と同じ（揺れの範囲）、スイッチのログも 1-1・1-3 で同じ数・同じ座標。残り: 位置と描くかどうかの正は ActiveObject のまま（一方向に写す。位置は段階 3、表示の旗と kill は派生を部品にする段階 4・5 で移す）。2-1 のスイッチを全部押す確かめは、押せる数が起動ごとに変わる（押す順が unordered_set のアドレスの順）ので数の一致では比べられない
  - [x] 段階 1 で見つけた不具合を修正（2026-11-10、edf12d65）: BLUE_SKY_DEBUG_PRESS_SWITCHES で押せるスイッチの数が起動ごとに 2・5・13 個と変わっていた。物体の一覧が unordered_set< ActiveObject* >（アドレスの順）で、2-1 では最後に書いた switch-m の turn-on がほかの全部のスイッチを break するため、switch-m が早く回ると残りが「入らなかった」になっていた。一覧を vector（加えた順）にし、更新・スイッチを押す所は添字で回す（イベントで物体が加わっても壊れない）。2-1 を 3 回起動して 3 回とも入った 13・目標地点へ動かします 24・着きました 23 で同じ
  - [x] ECS 移行の段階 2「目標地点・向きへの移動」完了（2026-11-10、fd200d78、doc/ECS移行計画.md の 3 章）: TargetLocationComponent・TargetDirectionComponent・TargetMoverComponent（窓口 TargetMover を ActiveObject が private で実装）・MoveToTargetSystem を足し、ActiveObjectManager の 3 つの unordered_map をやめた。set_target_* は窓口として残る。ActiveObjectManager::update の以前と同じ所から update_targets を呼ぶ（EntityManager::update では動かさない）。TargetLocationTest を MoveToTargetSystemTest に移して 12 件足した（テスト 366 件）。0-1・1-1・1-2・2-0・2-1 のスイッチ・目標地点のログは移す前と同じ数・同じ座標。残り: 剛体の速度は ActiveObject を通して触る（段階 3・H2 で部品から直接に）。向く先の物体は EntityId で持つが、生きているかは Entity で見る（kill した物体は今までどおり追う）
  - [x] ECS の効率の点検（2026-11-10、doc/ECS移行計画.md の 6 節。前提 : Entity は最終的に 1 万を超える）: ベンチマーク EcsBenchmark（1 万・10 万個。既定では走らない。--gtest_also_run_disabled_tests --gtest_filter=EcsBenchmark.*、54290822）・型の番号を通し番号にし get_component が何も作らない（039b39e7。Release で部品を引くのが約 4 分の 1、作るのが約半分）・Component::get_type_id() const を削除（b956c756）・remove_system の erase（01cfeefa）・ObjectRenderDataSystem がアニメーションを持つ物体だけを回す（BaseSystem に付け外しを知りたい部品の仕組み、9c0ecc9b）・RenderSystem の map とシェーダーを使い回す（d5e71fd2）・PerceptionSystem の表引きを 1 回にし近くない対象にレイを飛ばさない（722df99f）・ParticleRenderSystem は 2 つ以上でも壊れないことを確かめ、前提を static_assert で守る（e4c0289c）。テスト 375 件。残り: System の update（Release で 1 個 約 20 ns、10 万個で 2 ms）と作る・消すは構造の問題のまま
  - [x] 部品の持ち方の作り替え 完了（2026-11-10、doc/ECS移行計画.md の 6.6）: 置き場 StablePool（値をページに詰めて置き、場所は外すまで動かない。剛体の userPointer・GraphicsManager のカメラ・シーンのメンバが部品のポインタを持ち続けるため）と EntityId → 添字の表 SparseIndex（unordered_map より Release で引くのが約 7〜15 倍速い）（72bb2ae5）・EntityManager が部品と Entity を置き場に値で持つ（3bc263d2）・System の対象を密な配列に（d2542cb2）・1 体ごとの仮想関数をやめ System 単位で一度だけ呼ぶ（1c3ab399）。Release 10 万個の update 2.22 → 0.165 ms、作る 48.5 → 11.6 ms、引く 3.41 → 0.76 ms、消す 32.4 → 3.0 ms。テスト 375 → 385 件。1-1・2-1 のスイッチのログは基準と同じ
  - [x] ObjectRenderDataSystem・MoveToTargetSystem の一覧を、対象が 1 つ増減するたびに全部作り直して並べ替えるのをやめた（2026-11-10、9c9989ee、doc/ECS移行計画.md の 6.6）: core::ecs::EntityIdOrderedList（足すときはたいてい末尾に足すだけ・外すときは印を付けて次に読むときにまとめて詰める）。1 万個で 1 つ足す 0.838 → 0.000 ms・1 つ消す 1.385 → 0.050 ms（Debug）。テスト 385 → 392 件
  - [x] ECS 移行の段階 3「物理の同期と当たりのイベント」と H2「剛体の持ち主を 1 つに」完了（2026-11-10、doc/ECS移行計画.md の 3 章）: 剛体を RAII の持ち主 core::physics::RigidBody にし世界の生の new を unique_ptr に（480d2ad8）・ECS の剛体の userPointer を EntityId のタグに（34cb8cbb）・本編の剛体もタグにし、ecs::CollisionEventSystem が当たりを集めて互換の層（ActiveObjectManager）が二重ディスパッチを呼ぶ、物体の性質を CollisionTraitsComponent に（3f70cb95）・位置の正を TransformComponent に、PhysicsSyncSystem が剛体と同期、本編の剛体の持ち主を PhysicsBodyComponent に（fa636bda）・開発用 BLUE_SKY_DEBUG_VISIT_OBJECTS（プレイヤーをメダル・風船・梯子・ゴールの所へ置いて結果をログに出す、7ae506c0）。テスト 392 → 413 件。スイッチ・目標地点のログは 1-1・2-1・1-2・0-1・2-0 で移す前と同じ数、画面もほぼ同じ。0-1・2-0 でメダル・風船・梯子・ゴールの当たりが起きることを開発用の手段で確かめた
  - [x] MoveToTargetSystem::update_targets が目標を持たない物体も含め全対象を毎フレーム回す（1 万個で Debug 1.1 ms）。目標を持つ物体だけの一覧にした（2026-11-10、e721902e。1 万個で 1.42 → 0.000 ms）
  - [x] 物体のゆらぎの種が物体のアドレスで、起動ごとに画面が変わる（2-3）。Entity の番号を種にした（2026-11-10、2acea460）
  - [x] ECS 移行の段階 4「単純な種類を ECS だけに」一部完了（2026-11-10、doc/ECS移行計画.md の 3 章）: ObjectFactory・GameObjectRef（Lua の "GameObject"）・EntityObject を足し、動かない物と動く床（a9c8f7fe）・メダル（421d2f60）・傘（d6662315）・ロケット（e5e70543）・ゴール（378f4e00）を ECS だけの物体にした。使っていない Missile を消した（329e5ad5）。テスト 413 → 435 件。スイッチのログ・画面・BLUE_SKY_DEBUG_VISIT_OBJECTS の結果は移す前と同じ
  - [x] ECS 移行の段階 4 の残り（梯子・石・スイッチ・空間スイッチ）完了（2026-11-10、doc/ECS移行計画.md の 3 章の「4」の行）: 開発用 BLUE_SKY_DEBUG_THROW_STONES（石を全部拾い、スイッチ・敵・風船へ投げて結果をログに出す。並行の作業の docs のコミット ede57ac9 に一緒に入った）・相手側を GameObjectRef・EntityId で受け取る形に（on_collide_with_stone・on_collide_with_ladder、Player の石の一覧は GameObjectRef、間引きは EntityId。6812b8ae）・梯子（LadderComponent・ContactCacheComponent・ContactCacheSystem。87e3bfe3）・石（ThrowableComponent・SpinComponent の degree_per_frame。7bb44c3d）・スイッチと空間スイッチ（SwitchComponent・SwitchSystem・ObjectFactory::create_area_switch、ECS だけの物体どうしの当たり on_collide_entity_objects、デバッグの dynamic_cast< BaseSwitch* > をやめた。0a4f8a3a）。Ladder・Stone・BaseSwitch・Switch・AreaSwitch クラスを消した。テスト 435 → 448 件。スイッチ・目標地点のログ（1-1・2-1・1-2・0-1・2-0）・物体巡り・石投げの結果は移す前と同じ。残り : 石を投げる・当てるのは開発用の手段だけで確かめた（手で遊んではいない）。ActiveObject の種類は Player・Girl・Robot・Balloon（段階 5・6）
  - [x] ステージの形式を独自の .stage から TOML（.stage.toml）へ移した（2026-11-10、doc/ステージ形式の設計.md の 6 章。設計 3.3 の段階 1〜5）: 開発用 BLUE_SKY_DEBUG_DUMP_STAGE（53bd888b）・読む所と当てる所を分ける StageData / LegacyStageParser / StageBuilder（5a93a87e）・toml++ v3.4.0 と TomlStageParser・動き Action・DelayedCommand が Action を持つ（86f40eea）・変換ツール tools/stage_convert/convert_stage.py と 16 個の .stage.toml（d418eb56）・ゲームとステージ選びが .stage.toml を読む（d12a97c6）・古い形式を消した（1e193ee7）。テスト 448 → 461 件。16 個すべてで古い形式と作った物体の一覧・スイッチ・物体巡り・石投げ・画面が同じ（揺れの範囲）。残り : [environment]・[sounds]・when の条件・部品の上書き（段階 6）
  - [x] ステージの前後の文と背景（.intro・.outro の 24 個）を TOML（.intro.toml・.outro.toml）へ移した（2026-11-11、doc/ステージ形式の設計.md の 7 章）: 形式・変換ツール tools/stage_convert/convert_story_text.py・24 個の TOML・読む所 blue_sky/stage/StoryTextParser・StoryTextScene が TOML を読む（74c98f80）・全ファイルで黙って無視されていた layer-rotate を回転として当てた（6985b899）・古い形式を消した（cd7b75ea）。テスト 543 → 553 件。変える前と画面が同じ（回転を当てる前）・回転を書いた背景だけが変わることを 24 個で確かめた。回転で隅に黒い所が出たので、利用者の決定（2026-11-11）で回さない（13 年間の見た目）に戻した : 23 個から rotation を外し、変換ツールは layer-rotate を写さずコメントに（403ab81e。回転の軸は以前から画面の中心で、黒い所は大きさの不足。設計書 7.5）。1920x1080 などで背景が画面より小さく黒い帯が出ていたのは、利用者の決定（2026-11-11）で画面を覆うまで拡大するようにした（基準 1280x720 で係数 1、係数 = max( 幅 / 1280, 高さ / 720 )。設計書 7.5）。残り : ステージ選びから intro に入る流れは手で通していない
  - [x] intro・outro をステージのファイルの中の [intro]・[outro] にまとめた（2026-11-11、利用者の決定。doc/ステージ形式の設計.md 7.6）: .intro.toml・.outro.toml の 24 個を消し、StoryTextParser は表 1 つを読む形に（TomlStageParser は読み飛ばす）・intro の有無は表の有無で判定・変換ツールは .stage.toml に書き足す形に。テスト 636 → 637 件。変える前と intro・outro の場面の画面が差 0。残り : ステージ選びから intro に入る流れは手で通していない
  - [x] ECS 移行の段階 5「Balloon・Girl・Robot」完了（2026-11-10、doc/ECS移行計画.md の 3 章の「5」の行）: 風船（BalloonHoldComponent・BalloonHoldSystem、点滅は描画の部品の is_hidden。a1b5327c）・少女（GirlComponent・GirlSystem・FlickerComponent。3b626c62）・敵（行動をまとめた RobotBehaviorComponent・RobotBehaviorSystem、テクスチャは TextureHandle、巡回の地点は PatrolComponent。da5e50cd）を ECS だけの物体にし、Balloon・Girl・Robot クラスを消した。プレイヤーの状態は窓口 ecs::BalloonHolder・ecs::ChaseTarget をプレイヤーが実装して渡す。開発用 BLUE_SKY_DEBUG_LOG_ACTORS を足した。テスト 461 → 481 件。作った物体の一覧・様子のログ・スイッチ・物体巡り・石投げ・画面は移す前と同じ（揺れの範囲）。残り : 敵の注目 → 追う・プレイヤーが傷つくは単体テストだけで確かめた（遊んでいない）。Perception・Alert・PatrolSystem への寄せは物理の世界を 1 つにするとき（理由は計画書）。ActiveObject の種類は Player だけ（段階 6）
  - [x] ECS 移行の段階 6「Player」完了（2026-11-11、doc/ECS移行計画.md の 3 章の「6」の行と「消せる条件」）: 入力を値（PlayerInputComponent）にし開発用 BLUE_SKY_DEBUG_PLAYER_SCRIPT（決まった入力の並びを流してプレイヤーの様子をログに出す）を足した（e09cadd9）・プレイヤーを行動をまとめた部品（PlayerBehaviorComponent・PlayerBehaviorSystem・PlayerInputSystem）で ECS だけの物体にし Player・BalloonHolder・ChaseTarget を消した（e2452eb1）・ActiveObject・ActiveObjectManager・GameObject を消し ObjectUpdater と ecs::contact_rules に分けた（36758535）・持ち物を PlayerInventoryComponent・PlayerInventorySystem に切り出した（3b1c5a4d）。テスト 481 → 494 件。移す前（25a4df1b）と入力の並び・スイッチ・物体巡り・石投げ・物体の一覧・様子のログ・画面が揺れの範囲で同じ。残り : 行動の部品から移動・梯子・風船とロケット（動作の状態）・視点はまだ分けていない（理由は計画書）。手で遊んでは確かめていない。ActiveObjectPhysics は物理の世界の統一（下）まで残す
  - [x] 本編の物理の世界（ActiveObjectPhysics）と ECS の物理の世界（PhysicsManager）を PhysicsManager に統一する（決定 1）完了（2026-11-11、doc/ECS移行計画.md の 3 章の「7」の行）: PhysicsManager に地面・OBJ の当たりの形・自分と相手を除くレイ・接触の判定・置いた箱の判定・形の共有を足し、RigidBody に剛体の操作を足した（fb58ec0e）・本編を PhysicsManager 1 つ（GameMain が持ち、シーンを替えるときに clear）に移し ActiveObjectPhysics を消した（42903a1f）・BulletPhysics を消し RigidBody::get を private にした（de0e9039）。値（重力・刻み・摩擦・形・振り分け）は変えていない。テスト 494 → 508 件。移す前と入力の並び・スイッチ・物体巡り・石投げ・物体の一覧・様子・画面が揺れの範囲で同じ、ECS のテストシーンも落ちない。Bullet の型が core/physics の外に残るのは core/math の変換と BulletDebugDraw だけ。残り : 手で遊んでいない。シーンを続けて替える確かめは実機でしていない。敵の Perception・Alert・PatrolSystem への寄せはしていない（理由は計画書の「5」の行）
  - [x] D3「描画の窓口が大きすぎる」完了（2026-11-11、doc/描画の窓口の分割.md）: GraphicsManager の関数を 11 の役割に分けて使う所を数え、使う側の使い方に合わせて小さな窓口 4 つに分けた（GraphicsManager が全部実装する）。ResourceResolver（引くだけ）・ResourceLoader（読む・作る）・RenderSettings（空・地面・色・線・紙）・Canvas2D（2D と文字）。run_action の set・fade の描画の部分は stage::StageLook に移した。使われていない関数 8 個を消した（4a65f31e・91d17036・446ccf2b・a2b51ac0・824d2e94）。偽物（test/graphics/FakeGraphics.h）でテスト 27 件（508 → 535 件）。全シーンと 7 ステージを移す前の exe と撮り比べ、揺れの幅に収まる。残り: フレームの流れ・フェード・デバッグ表示・低レベルは分けていない（使うのはシーン・GameMain・シェーダーだけ。シーンをテストするときに使う側に合わせて作る）
  - [x] 見つけた不具合（H1 とは別。~GameMain の最初でシーンを壊して直した）: game_play のシーンを開いたまま閉じると終了時に落ちる。GameMain のメンバの破棄の順で settings_ が scene_ より先に壊れ、GamePlayScene の fov_subscription_ が壊れた SettingStore から購読を外そうとする（crash.log : SettingStore::unsubscribe ← ~GamePlayScene ← ~GameMain）

### ~~extern/game の Sound/SoundManager を core に統合~~ [完了]
- [x] 対応済み（cbae6686）— 実装は core だけだったので、game::Sound・game::SoundManager の中身を core::Sound・core::sound::SoundManager に取り込み、extern/game から削除

### ~~ライト方向がハードコード~~ [完了]
- [x] 対応済み — GraphicsManager::set_light_direction / get_light_direction / reset_light_direction（core::graphics::LightDirection）。既定は以前と同じ。Lua は set_light_direction( x, y, z )
- 残り: シーンが変えた向きは次のシーンへ持ち越す（Scene の切り替えで reset するかは未決）。DebugScene・GamePlayScene は今も定数バッファに自前で光を書いている

### ~~シェーダーホットリロード後に effect_technique が古いまま~~ [完了]
- [x] 対応済み — 277ce0c4（読み直しの後に refresh_all_shaders で全シェーダーの technique を取り直す）と 1bba4f84（自前の Effect は取得済みの technique のオブジェクトを残して中身を入れ替える）。読み直しの成功・失敗を実機で確かめた

### ~~同種 ActiveObject 間でシェーダーを個別保持できない~~ [完了]
- [x] 対応済み — 原因は load_model が名前でモデルを使い回し、モデルのシェーダー一覧も共有していたこと。GraphicsManager::clone_model_with_shaders と ActiveObject::make_model_unique（Lua: make_model_unique( o )）で、そのオブジェクトだけのモデル・シェーダーにできる。Model の複製で線が消えていたのも直した（線は shared_ptr で共有）
- 残り: 複製したモデル・シェーダーは GraphicsManager が持ったまま（シーンを出ても解放しない）

### ~~ConstantBuffer の Usage/更新方式の使い分け~~ [完了]
- [x] 対応済み — 作るときに ConstantBufferUsage::DYNAMIC（Map(WRITE_DISCARD)）を選べる。既定は DEFAULT。フレーム・フレーム描画・共有オブジェクト・ActiveObject の world とボーン・ECS の RenderSystem / ParticleRenderSystem を DYNAMIC にした

### ~~シャドウマップの far clip が固定値~~ [完了]
- [x] 対応済み — core::graphics::ShadowMap::set_clip / set_far_clip（既定 1〜500）。setup_shadow_map で作り直すと既定に戻る

---

## 重要度: 低 / コード整理・最適化

### ~~GraphicsManager.cpp のシェーダー include を別ファイルに分離~~ [完了]
- [x] 対応済み — blue_sky/graphics/shader/AllShaders.h

### ~~setup_default_shaders() の関数名と責務分割~~ [完了]
- [x] 対応済み — create_default_shaders / select_shadow_map_shaders / setup_screen_rectangles に分け、setup_default_shaders はこの順に呼ぶだけ

### ~~2D 描画に法線を使っている~~ [完了]
- [x] 対応済み — 入力レイアウト "2d"（位置・UV。メッシュの頂点から法線を読み飛ばす）を main2d の頂点シェーダーから作り、フェーダー・ポストエフェクト・Flat2D・シャドウマップのデバッグ表示で使う。HLSL は COMMON_2D_INPUT
- 残り: 頂点バッファ自体は法線入りのまま（2D 専用の矩形メッシュは作っていない）

### ~~Entity::get_component() の const 正確性~~ [完了]
- [x] 対応済み（cbae6686）— 足す・外すは非 const、const の Entity からは const のコンポーネント。System は持ち主の EntityManager から得る

### ~~BulletPhysics::get_dynamics_world() を削除~~ [完了]
- [x] 対応済み（cbae6686）— 世界そのものを出さず ray_test・contact_test の問い合わせだけを出す。PhysicsManager の同名の関数（呼び出し元なし）も削除。テスト BulletPhysicsTest

### ~~CollisionShape の共有~~ [完了]
- [x] 対応済み（cbae6686）— 種類と大きさで形をキャッシュして共有する。テスト BulletPhysicsTest

### ~~AnimationPlayer の整理~~ [完了]
- [x] 対応済み（cbae6686・22bb672c）— 不要な別名・定数を削除、値を返さない代入演算子をコピー禁止に。定数バッファは ActiveObject が持ち、AnimationPlayer はボーン行列の計算（calculate_bone_matrices）だけ

### ~~シャドウマップカスケード幅の動的設定~~ [完了]
- [x] 対応済み — core::graphics::ShadowMap::set_cascade_width（既定 10 / 50 / 150 / 9999）

### ~~RenderTargetTexture の MipLevels/SampleDesc 可変化~~ [完了]
- [x] 対応済み — create_render_target_texture( format, RenderTargetTextureOptions )。既定はミップ 1 段・画面と同じ MSAA。ミップ 2 段以上は resolve_for_sampling でミップを作る

### ~~サウンド更新の別スレッド化~~ [完了]
- [x] 対応済み（cbae6686）— SoundManager::start_update_thread（16ms ごと）。一覧は SoundManager の、音の操作は音ごとのロックで守る。メインスレッドが止まっても BGM の補充が続く

### ~~その他の細かい整理~~ [完了]
エンジン本体（source/blue_sky・core・Scene・GameObject・Main.cpp・media/shader）の `@todo` / `TODO` 86 個を一つずつ判断し、すべて片付けた（残り 0 個。案として残すものは、何をすれば良いかの説明に書き換えた）。

- [x] GameMain の ActiveObject の色 — 解決済み。色はシェーダーの color パラメータで変え、1 つだけ変えたいときは make_model_unique で自分だけのモデルにする
- [x] GameMain の create_object() の引数・例外化 — 解決済み（42b42f8e で知らない名前は nil とログ）。さらに対応済み : スクリプトから nil を渡すと落ちていた関数（set_loc・clone_object・clone_model・set_post_effect_shader など 14 個）は、スクリプトのエラー（ScriptError）にする。C++ の関数が投げた例外は sol2 が Lua のエラーに変え、exec が ScriptError として投げることを確かめた（テスト ScriptManagerTest）
- [x] GameMain の雑多な整理 — 解決済み（該当の @todo はもう無い）。ファンクションキーの別名 enum Key は削除し VK_* を直接使う
- 案 : スクリプトからシェーダーを作る（GraphicsManager::create_default_shaders に、やり方を書いた）
- [x] 定数バッファの更新頻度・時間の置き場所 — 解決済み（1 フレーム 1 回の小さな更新。理由をコメントに書いた）
- 案（最適化。全シーンで FPS 60 が出ているので今は不要）: シャドウマップの描画の高速化、定数バッファを必要なステージだけに結ぶ（FlatShader・MatcapShader・LitShader・UnicolorShader・TessellationMatcapShader・post_effect::DefaultShader・GraphicsManager の線の描画）、Model::render をシェーダーごとにまとめる、AnimationPlayer で必要なボーン行列だけ計算する。方針は blue_sky/graphics/shader/Shader.h の説明に 1 つにまとめた
- [x] draw_text_at_center の高速化 — 解決済み（使うのは「読み込み中」の 1 回だけ）
- [x] SkinningAnimationSet の整理 — 対応済み : オフセット行列を new したポインタで持ち、コピーすると二重に解放する形だった。値で持つ（テスト SkinningAnimationSetTest）
- 案 : テクスチャごとのシェーダーステージ。テクスチャはピクセルシェーダーに結び、ほかのステージで使うものは各シェーダーの bind() で結ぶ（Shader.h に説明）
- 案 : スキニングの有無でシェーダーの型を分ける。今はスキニングの定数バッファがあるときだけ結ぶ（各シェーダーに説明）
- [x] Scene の各所 — 対応済み : CanvasTestScene のファイル static 変数（回転・拡大・ペンの状態がシーンを出ても残った）をメンバに。GamePlayScene の風船の const_cast をやめた。GamePlayScene に入るたびに "rectangle" のモデルとメッシュを作り直して溜め、GraphicsManager の画面の矩形の名前も奪っていたのを、使い回しに。ステージ選択・エンディングの cloth.png とストーリーの背景が同じテクスチャ名 "bg" で、先に読んだ画像が後のシーンに出ていたのを、名前を分けた。MusicGamePrototypeScene が入るたびにシェーダーの複製を溜めていたのを直した。GamePlayScene が Direct3D11/Sprite.h を直接使っていたのを抽象の Sprite.h に
- 案 : Scene の描画の GraphicsManager への移行。ほかのシーンでも同じ描画が要るようになったら移す（GamePlayScene.h に説明）
- 案 : BackBufferTexture と Texture の共通化。スワップチェーンへの解決があるので別にしている（BackBufferTexture.h に説明）
- 案 : core::graphics::Shader のパラメータ。名前で設定・取得する形はできている。既定値は数だけで、VECTOR・COLOR の既定値が要るときに型ごとに持たせる
- [x] core::graphics::GraphicsManager を太らせる — コメントを削除（作り手から受け取る今の形で困っていない）
- [x] そのほか @todo で見つかった不具合 — 対応済み :
  - ShadowMap の光の位置・行列が static で、作り直したゲーム（デバイスロストからの復旧）とも共有されていた → メンバに
  - Direct3D11・ShadowMap のデバイス・スワップチェーン・深度ステンシルが生ポインタで、コンストラクタの途中で例外が出るとリークした → com_ptr に
  - 法線の変換がワールド行列をそのまま掛けていて、拡大縮小で法線が傾き長さも変わった → 余因子行列で変換して長さを 1 に（common.hlsl）
  - PortAudio の出力（44100 Hz）で 22050 Hz の音楽 5 曲（road・semi・tokyo-shojo・tokyo-shojo-vocal・washer）が倍の速さで鳴っていた → 読み出しで周波数を合わせる（SampleRateStepper。テスト SampleRateStepperTest）。**耳での確認はまだ**
  - 目標の位置への移動（ステージの set_target_location）が、速いときに目標の周りを行ったり来たりして着かないことがあり、着いた後も最後の速度が残っていた → このフレームで届くなら着いたことにし、目標の位置に合わせて止める（テスト TargetLocationTest）
  - .obj の読み込みで、範囲外の番号でそのまま配列を読み、UV の無い "1//3" を誤読していた → ファイル名と行番号付きの例外、UV が無ければ ( 0, 0 )、多角形は三角形に分ける（テスト ObjFaceVertexTest）
  - MeshBuffer の中身が空の update_vertex_buffer / update_index_buffer（呼んでも何も起きない）を削除
  - CityGenerator の道路の左右の判定の重複を RoadNode::get_side_of に
- 残り（@todo には無かったが、同じ種類の問題）: CityGenerator・GeometryShaderCanvasTestScene も、作るたびに同じ名前のモデル・メッシュを作り直して古いものを溜める

## NPR コード品質改善（ブランチ refactor/npr-code-quality）
- [x] ② テクスチャ読み戻しを `core/graphics/Direct3D11/TextureReadback` に共通化（dump と neural の重複解消）
- [x] ③ 死にコード削除（DebugScene の未使用 hand_drawing_shader_）
- [x] ①④⑤ NPR パイプラインを `blue_sky::graphics::NeuralNprEffect` に抽出（DebugScene から状態24+ロジック150行を撤去、定数化、診断は imgui 内 dev ツールとして維持）
- [x] ⑥ ノイズ生成を `CoherentNoise.h` の `step_coherent_noise()` に自由関数化＋単体テスト（std≈1 検証、CoherentNoiseTest）
- 補足: recolor は HLSL のため C++ 単体テスト対象外。読み戻しは D3D デバイス依存でスモークのみ
