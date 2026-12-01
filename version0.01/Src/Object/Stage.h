#pragma once
#include <memory>
#include <vector>
#include <map>
#include <DxLib.h>
#include "Common/Transform.h"

class ResourceManager;
class LightManager;
class Planet;
class Skull;
class Player;
class Destroyer;
class BossEnemy;

class Stage
{
public:
public:
	// ステージの切り替え間隔
	static constexpr float TIME_STAGE_CHANGE = 1.0f;

	// 月のデフォルトワールド座標
	static constexpr VECTOR DEFAULT_MOON_POS = { 12000.0f, 43000.0f, 150000.0f };

	// 月光（主光源）の到達半径と色
	static constexpr float MOON_LIGHT_RANGE = 100000.0f;
	static constexpr COLOR_F MOON_LIGHT_COLOR = { 2.4f, 2.15f, 1.7f, 1.0f };

	// 月光の照り返し（補助光）のオフセット高さ・到達半径・色
	static constexpr float MOON_BOUNCE_HEIGHT_OFFSET = 2500.0f;
	static constexpr float MOON_BOUNCE_LIGHT_RANGE = MOON_LIGHT_RANGE / 3;
	static constexpr COLOR_F MOON_BOUNCE_LIGHT_COLOR = { 0.65f, 0.80f, 1.25f, 1.0f };
	// ステージ名
	enum class NAME
	{
		MAIN_PLANET,
		BOSS_STAGE,
	};

	// コンストラクタ
	Stage(Player& player, Destroyer& destroyer, BossEnemy& centaur);

	// デストラクタ
	~Stage(void);

	void Init(void);
	void Update(void);
	void Draw(void);

	// ステージ変更
	void ChangeStage(NAME type);

	// 対象ステージを取得
	std::weak_ptr<Planet> GetPlanet(NAME type);

private:
	// シングルトン参照
	ResourceManager& resMng_;
	LightManager* lightManager_;

	Player& player_;
	Destroyer& destroyer_;
	BossEnemy& bossEnemy_;

	// ステージアクティブになっている惑星の情報
	NAME activeName_;
	std::weak_ptr<Planet> activePlanet_;

	// 惑星
	std::map<NAME, std::shared_ptr<Planet>> planets_;

	// 骸骨オブジェクト
	std::vector<std::shared_ptr<Skull>> skulls_;

	// 空のPlanet
	std::shared_ptr<Planet> nullPlanet = nullptr;

	float step_;

	int flameEffectRes_;      // エフェクトの元データ（リソースハンドル）
	std::vector<int> flamePlayingHandles_;  // 現在再生中のエフェクト（再生ハンドル）
	std::vector<int> pointLightHandles_;

	int moonPSHandle_ = -1;  // 月描画用ピクセルシェーダー
	int moonDummyTex_ = -1;  // シェーダー描画用の1x1ダミーテクスチャ
	VECTOR moonWorldPos_; // 月のワールド座標（見た目と光源で共有）

	int doorFrameIdx_ = -1; // "Door" フレームのインデックス
	int mesh0FrameIdx_ = -1; // "Mesh_0"（鳥居など）フレームのインデックス
	VECTOR doorMin_ = { 0.0f, 0.0f, 0.0f }; // 扉開口部の最小ワールド座標
	VECTOR doorMax_ = { 0.0f, 0.0f, 0.0f }; // 扉開口部の最大ワールド座標
	float doorMaxZ_ = 65000.0f; // ドアのボス部屋側の端（Z座標）
	int doorConstBufHandle_ = -1; // 扉ポータル用定数バッファハンドル (b6)
	int moonScreen_ = -1; // 遮蔽マスク用スクリーン
	int godRayPSHandle_ = -1; // 光芒用ピクセルシェーダー

	void MakeMainStage(void);

	// 環境オブジェクト
	void MakeEnvironment(void);
};