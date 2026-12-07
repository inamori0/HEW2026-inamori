#include "App.h"
#include "AnimatorComponent.h"
#include "CameraController.h"
#include "CollisionTests.h"
#include "GameObject.h"
#include "GameScene.h"
#include "Material.h"
#include "ModelReader.h"
#include "MonoBehavior.h"
#include "PlayerController.h"
#include "Gamepad.h"
#include "PrefabRegistry.h"
#include "ResultScene.h"
#include "SpriteRendererComponent.h"
#include "SpriteVertex.h"
#include "TextLabel.h"
#include "TitleScene.h"
#include "WindowSettings.h"

#include <Windows.h>
#include <memory>

App::App(const std::string& cmdLine) : cmdLine(cmdLine),
wnd(WIN_WIDTH, WIN_HEIGHT, L"DXPractice"),
renderer(wnd.GetRenderer()), debugRenderer(renderer),
textRenderer(renderer, L"Consolas", 18),
renderSystem(RenderSystem(renderer)),
gameContext{
	renderer, physicsSystem, scriptSystem, animationSystem, renderSystem, camera,
	wnd.keyboard, wnd.mouse,soundManager,wnd
},
sceneManager(gameContext)
{
	gameContext.sceneManager = &sceneManager;
}

App::~App()
{
	soundManager.Shutdown();
}

int App::Run()
{
	Init();

	timer.Mark();
	while (true)
	{
		if (const auto exitCode = Window::ProcessMessages())
		{
			return 0;
		}

		//const float deltaTime = timer.Mark();
		// 毎フレームの実経過時間を測る。
		const float measuredDeltaTime = timer.Mark();

		// 1フレームで進めるゲーム時間に上限を設ける。
		const float deltaTime =
			std::min(measuredDeltaTime, 1.0f / 30.0f);

		// コントローラーの入力を 1 フレームに 1 回読む
		Gamepad::Get().Update();

		HandleInput(deltaTime);
		Update(deltaTime);
		Draw(deltaTime);

		wnd.keyboard.EndFrame();
	}
}

void App::Init()
{
	//XAudio2と音声出力先を初期化
	const HRESULT soundResult = soundManager.Initialize();
	if (FAILED(soundResult))
	{
		OutputDebugStringA("SoundManagerの初期化に失敗しました");
	}

	RegisterPrefabs();
	RegisterCollisionTests();


	sceneManager.Register<TitleScene>("Title");
	sceneManager.Register<GameScene>("Game");
	sceneManager.Register<ResultScene>("Result");
	sceneManager.RequestChange(sceneManager.IsRegistered(cmdLine) ? cmdLine : "Title");

	wnd.mouse.EnableRaw();
	imGui.Init(wnd.GetHwnd(), renderer.GetDevice().Get(), renderer.GetContext().Get());
}

void App::Update(float deltaTime)
{
	soundManager.Update();

	Scene* scene = sceneManager.GetCurrScene();
	if (scene && !sceneManager.IsTransitioning())
	{
		if (editor.ShouldTick())
		{
			scene->Update(deltaTime);
			scene->OnUpdate(deltaTime);
			scriptSystem.Update(deltaTime);
			physicsSystem.Update(deltaTime);
			scriptSystem.LateUpdate(deltaTime);
			animationSystem.Update(deltaTime);
		}
		scene->FlushPending();
	}
	sceneManager.Update(deltaTime); // switch happens here
	
}

void App::HandleInput(float deltaTime)
{
#ifndef NDEBUG
	if (wnd.keyboard.KeyIsTriggered(VK_F1))
	{
		editor.ToggleVisible(sceneManager);
	}
#endif

}

void App::Draw(float deltaTime)
{
	renderer.BeginFrame(0, 0, 0);
	imGui.BeginFrame();
	textRenderer.Begin();

	debugRenderer.Begin();

	// ズームはゲームプレイ中だけにする。
	// 編集モードや一時停止中は、エディターの座標操作がずれないよう通常倍率に戻す。
	const bool useGameplayZoom =
		sceneManager.GetCurrSceneName() == "Game" &&
		!editor.IsEditMode() &&
		!editor.IsPaused();

	renderer.Set2DViewRange(
		useGameplayZoom
		? CameraController::gameplayViewRange
		: editor.GetViewRange());

	renderer.SetView(camera.GetView());
	renderer.Set2DMode();
	renderSystem.Render();

	if (Scene* scene = sceneManager.GetCurrScene())
	{
		DrawTextLabels(*scene);

		// 編集モードではエディター側が枠を描くので、ここでは描かない。
		// 「当たり判定を表示」のチェックで消せるようにする
		if (editor.IsVisible() &&
			editor.ShowColliders() &&
			!editor.IsEditMode())
		{
			DebugRender(*scene);
		}
		DebugTextRender(*scene, deltaTime);
		scene->OnDrawUI(textRenderer);
	}

	editor.Draw(sceneManager, camera);

	debugRenderer.Flush(renderer);
	textRenderer.Flush(renderer);

	imGui.EndFrame();
	renderer.EndFrame();
}

void App::DebugRender(Scene& scene)
{
	// 当たり判定の枠を表示
	for (auto& go : scene.GetObjects())
	{
		if (auto* col = go->GetComponent<BoxCollider2D>())
		{
			debugRenderer.DrawBox(
				col->GetWorldOBB().GetCorners(),
				{0, 1, 0, 1});
		}
	}
}

void App::DebugTextRender(Scene& scene, float deltaTime)
{
	textRenderer.DebugLine("%.1f fps  (%.2f ms)", deltaTime > 0.f ? 1.f / deltaTime : 0.f, deltaTime * 1000.f);
	textRenderer.DebugLine("scene %s", sceneManager.GetCurrSceneName().c_str());
	textRenderer.DebugLine("objects %zu", scene.GetObjects().size());
	textRenderer.DebugLine(TextColor::Cyan, "cam y %.0f", camera.GetPosition().y);
	if (editor.IsEditMode())
	{
		textRenderer.DebugLine(TextColor::Yellow, "EDIT MODE - game stopped (F1 > Play)");
	}

	// 壁のぼりの調査用。プレイヤーの状態を出す
	for (auto& go : scene.GetObjects())
	{
		const auto* player = go->GetComponent<PlayerController>();

		if (player == nullptr)
		{
			continue;
		}

		textRenderer.DebugLine(
			TextColor::Cyan,
			"dash %d  ground %d  wall %d (n %.0f)  climb %d  ceil %d",
			player->IsDashing() ? 1 : 0,
			player->IsGrounded() ? 1 : 0,
			player->IsTouchingWallDebug() ? 1 : 0,
			player->GetWallNormalXDebug(),
			player->IsWallClimbingDebug() ? 1 : 0,
			player->IsTouchingCeilingDebug() ? 1 : 0);

		textRenderer.DebugLine(
			TextColor::Cyan,
			"dir %.0f  kicklock %.2f  contacts %d  stamina %.0f%%  hang %.2f",
			player->GetDashDirection(),
			player->GetWallKickLockTimer(),
			player->GetContactCountDebug(),
			player->GetStaminaRatio() * 100.f,
			player->GetCeilingHangTimerDebug());

		textRenderer.DebugLine(
			TextColor::Cyan,
			"vy %.0f  grav %.0f  loop %d  walltop %d  knock %d  slide %d",
			player->GetVelocityYDebug(),
			player->GetGravityDebug(),
			player->IsLoopMovementDebug() ? 1 : 0,
			player->IsWallTopTransitioningDebug() ? 1 : 0,
			player->IsCeilingKnockbackDebug() ? 1 : 0,
			player->IsSlidingDebug() ? 1 : 0);

		break;
	}
}

void App::DrawTextLabels(Scene& scene)
{
	const DirectX::XMFLOAT2 camPos = camera.GetPosition();

	for (const auto& obj : scene.GetObjects())
	{
		const auto& textLabel = obj->GetComponent<TextLabel>();

		if (!textLabel || textLabel->text.empty())
		{
			continue;
		}

		if (textLabel->isDrawingScreen)
		{
			textRenderer.DrawScreen(textLabel->text, textLabel->posOffset);
		}
		else
		{
			const DirectX::XMFLOAT3 pos = obj->GetTransform()->GetPosition();
			textRenderer.DrawWorld(textLabel->text, {
				                       pos.x + textLabel->posOffset.x,
				                       pos.y + textLabel->posOffset.y
			                       });
		}
	}
}
