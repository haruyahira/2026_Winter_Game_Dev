#include "Application.h"

#include <DxLib.h>
#include <EffekseerForDXLib.h>

#include "Common/FpsController.h"
#include "Manager/InputManager.h"
#include "Manager/ResourceManager.h"
#include "Manager/SceneManager.h"

Application* Application::instance_ = nullptr;
int Application::screenWidth_ = Application::SCREEN_SIZE_X;
int Application::screenHeight_ = Application::SCREEN_SIZE_Y;

const std::string Application::PATH_IMAGE = "Data/Image/";
const std::string Application::PATH_MODEL = "Data/Model/";
const std::string Application::PATH_EFFECT = "Data/Effect/";
const std::string Application::PATH_MAGIC = "Data/Magic/";
const std::string Application::PATH_SHADER = "Data/Shader/";
const std::string Application::PATH_WEAPON = "Data/Weapon/";

void Application::CreateInstance(void)
{
	if (instance_ == nullptr)
	{
		instance_ = new Application();
	}
	instance_->Init();
}

Application& Application::GetInstance(void)
{
	return *instance_;
}

void Application::Init(void)
{
	// アプリケーションの初期設定
	SetWindowText("SoloArcanaOffline");

#ifdef _DEBUG
	// デバッグ（2画面テスト）時はウィンドウモード＆二重起動許可にする
	screenWidth_ = 1280;
	screenHeight_ = 720;
	SetGraphMode(screenWidth_, screenHeight_, 32);
	ChangeWindowMode(TRUE);            // ウィンドウモードで起動
	SetAlwaysRunFlag(TRUE);            // 裏画面いっても通信・ゲームを動かす
	SetDoubleStartValidFlag(TRUE);     // 同じexeの二重起動を許可する
#else
	// 本番ビルド時は内部解像度を 16:9 (1920x1080) に固定してフルスクリーン化
	screenWidth_ = 1920;
	screenHeight_ = 1080;
	SetGraphMode(screenWidth_, screenHeight_, 32);
	ChangeWindowMode(FALSE);

	// モニター解像度（16:10など）に合わせてアスペクト比を維持したまま自動拡大する
	SetFullScreenResolutionMode(DX_FSRESOLUTIONMODE_DESKTOP);
	SetFullScreenScalingMode(DX_FSSCALINGMODE_BILINEAR);
#endif

	// DxLibの初期化
	SetUseDirect3DVersion(DX_DIRECT3D_11);
	SetWaitVSyncFlag(FALSE);

	isInitFail_ = false;
	if (DxLib_Init() == -1)
	{
		isInitFail_ = true;
		return;
	}

	// マウスカーソルを非表示にし、画面中央に初期配置
	SetMouseDispFlag(FALSE);
	SetMousePoint(screenWidth_ / 2, screenHeight_ / 2);

	// Effekseerの初期化
	InitEffekseer();

	// キー制御初期化
	SetUseDirectInputFlag(true);
	InputManager::CreateInstance();

	// リソース管理初期化
	ResourceManager::CreateInstance();

	// シーン管理初期化
	SceneManager::CreateInstance();
}

void Application::Run(void)
{
	FpsController fpsController;

	auto& inputManager = InputManager::GetInstance();
	auto& sceneManager = SceneManager::GetInstance();

	// ゲームループ
	while (ProcessMessage() == 0 && CheckHitKey(KEY_INPUT_ESCAPE) == 0)
	{
		fpsController.Update();
		inputManager.Update();
		sceneManager.Update();

		sceneManager.Draw();
		fpsController.Draw();

		ScreenFlip();

		fpsController.Wait();
	}
}

void Application::Destroy(void)
{
	InputManager::GetInstance().Destroy();
	ResourceManager::GetInstance().Destroy();
	SceneManager::GetInstance().Destroy();

	// Effekseerを終了する。
	Effkseer_End();

	// DxLib終了
	if (DxLib_End() == -1)
	{
		isReleaseFail_ = true;
	}

	delete instance_;
}

bool Application::IsInitFail(void) const
{
	return isInitFail_;
}

bool Application::IsReleaseFail(void) const
{
	return isReleaseFail_;
}

Application::Application(void)
{
	isInitFail_ = false;
	isReleaseFail_ = false;
}

void Application::InitEffekseer(void)
{
	if (Effekseer_Init(8000) == -1)
	{
		DxLib_End();
	}

	SetChangeScreenModeGraphicsSystemResetFlag(FALSE);

	Effekseer_SetGraphicsDeviceLostCallbackFunctions();
}