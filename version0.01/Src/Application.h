// Src/Application.h
#pragma once
#include <string>

class Application
{
public:
	// 基準となるデフォルトスクリーンサイズ
	static constexpr int SCREEN_SIZE_X = 1024;
	static constexpr int SCREEN_SIZE_Y = 640;

	// モニターに合わせた実際の画面サイズを取得する関数
	static int GetScreenWidth(void) { return screenWidth_; }
	static int GetScreenHeight(void) { return screenHeight_; }

	// データパス関連
	//-------------------------------------------
	static const std::string PATH_IMAGE;
	static const std::string PATH_MODEL;
	static const std::string PATH_EFFECT;
	static const std::string PATH_MAGIC;
	static const std::string PATH_SHADER;
	static const std::string PATH_WEAPON;
	//-------------------------------------------

	// 明示的にインスタンスを生成する
	static void CreateInstance(void);

	// 静的インスタンスの取得
	static Application& GetInstance(void);

	// 初期化
	void Init(void);

	// ゲームループの開始
	void Run(void);

	// リソースの破棄
	void Destroy(void);

	// 初期化成功／失敗の判定
	bool IsInitFail(void) const;

	// 解放成功／失敗の判定
	bool IsReleaseFail(void) const;

private:
	// 静的インスタンス
	static Application* instance_;

	// 実際の画面解像度
	static int screenWidth_;
	static int screenHeight_;

	// 初期化失敗
	bool isInitFail_;

	// 解放失敗
	bool isReleaseFail_;

	Application(void);
	Application(const Application& manager) = default;
	~Application(void) = default;

	// Effekseerの初期化
	void InitEffekseer(void);
};