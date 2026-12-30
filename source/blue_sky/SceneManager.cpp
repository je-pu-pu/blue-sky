#include "SceneManager.h"

#include <Scene/TitleScene.h>
#include <Scene/StageSelectScene.h>
#include <Scene/GamePlayScene.h>
#include <Scene/StoryTextScene.h>
#include <Scene/EndingScene.h>

#include <Scene/DebugScene.h>
#include <Scene/CanvasTestScene.h>
#include <Scene/Canvas3DScene.h>
#include <Scene/LabScene.h>
#include <Scene/TransformTestScene.h>
#include <Scene/ParticleSystemTestScene.h>
#include <Scene/GeometryShaderCanvasTestScene.h>

#include <Scene/PhysicsTestScene.h>
#include <Scene/MusicGamePrototypeScene.h>
#include <Scene/ChaseScene.h>
#include <Scene/EnemyAiTestScene.h>
#include <Scene/PauseMenuScene.h>
#include <Scene/OptionsScene.h>

#include <blue_sky/GameMain.h>

namespace blue_sky
{

/**
 * 全てのシーンを登録する
 * 
 * 新しいシーンを追加した場合は、ここに登録コードを追加する必要がある
 */
void SceneManager::register_all_scene()
{
	register_scene< TitleScene >();
	register_scene< StageSelectScene >();
	register_scene< GamePlayScene >();

	register_scene< StoryTextScene >( "stage_intro", [] ( GameMain& game_main ) { return new StoryTextScene( game_main, "intro", "game_play" ); } );
	register_scene< StoryTextScene >( "stage_outro", [] ( GameMain& game_main ) { return new StoryTextScene( game_main, "outro", "stage_select" ); } );

	register_scene< EndingScene >();

	register_scene< DebugScene >();
	register_scene< CanvasTestScene >();
	register_scene< Canvas3DScene >();
	register_scene< LabScene >();
	register_scene< TransformTestScene >();
	register_scene< ParticleSystemTestScene >();
	register_scene< GeometryShaderCanvasTestScene >();

	register_scene< PhysicsTestScene >();
	register_scene< MusicGamePrototypeScene >();
	// 同じシーンクラスを形状違いで2つ登録（機構は共通・地形/敵/目標だけ切り替え）
	register_scene< EnemyAiTestScene >( "enemy_ai_test",       [] ( GameMain& game_main ) { return new EnemyAiTestScene( game_main, EnemyAiTestScene::StageKind::Compact ); } );
	register_scene< EnemyAiTestScene >( "enemy_ai_test_large", [] ( GameMain& game_main ) { return new EnemyAiTestScene( game_main, EnemyAiTestScene::StageKind::Large ); } );
	register_scene< ChaseScene >( ChaseScene::name,       [] ( GameMain& game_main ) { return new ChaseScene( game_main, ChaseScene::StageKind::Small ); } );
	register_scene< ChaseScene >( ChaseScene::large_name, [] ( GameMain& game_main ) { return new ChaseScene( game_main, ChaseScene::StageKind::Large ); } );

	register_scene< PauseMenuScene >();
	register_scene< OptionsScene >();
}

} // namespace blue_sky
