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
	// ステージの切り替え間隔
	static constexpr float TIME_STAGE_CHANGE = 1.0f;

	// 月のデフォルトワールド座標
	static constexpr VECTOR DEFAULT_MOON_POS = { 12000.0f, 43000.0f, 150000.0f };

	// 月光（主光源）の到達半径と色
	static constexpr float MOON_LIGHT_RANGE = 130000.0f;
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

	// ボス部屋の炎を1つずつ着火する演出を開始する
	void StartBossFlameIgnition(void);

private:
	// 炎の配置データ構造体
	struct FlameData
	{
		VECTOR pos;         // ワールド座標
		float scale;        // 炎の大きさ倍率（1.0f が基準）
		COLOR_F color;      // 炎とライトの基本色 (0.0f ～ 1.0f)
		float intensity;    // ライトの明るさ倍率
		float lightRange;   // ライトの届く距離
	};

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

	int flameEffectRes_;                        // 道中用エフェクトリソースハンドル
	int redFlameEffectRes_ = -1;                // ボス部屋用エフェクトリソースハンドル
	std::vector<int> flamePlayingHandles_;      // 道中の再生中エフェクトハンドル
	std::vector<int> bossFlamePlayingHandles_;  // ボス部屋の再生中エフェクトハンドル
	std::vector<int> pointLightHandles_;

	// ボス部屋用の炎リスト・順次着火演出用
	std::vector<FlameData> bossRedFlames_;
	size_t nextIgniteIndex_ = 0;
	float igniteTimer_ = 0.0f;
	bool isIgniting_ = false;

	int moonPSHandle_ = -1;  // 月描画用ピクセルシェーダー
	int moonDummyTex_ = -1;  // シェーダー描画用の1x1ダミーテクスチャ
	VECTOR moonWorldPos_;    // 月のワールド座標（見た目と光源で共有）

	int doorFrameIdx_ = -1;                  // "Door" フレームのインデックス
	int mesh0FrameIdx_ = -1;                 // "Mesh_0"（鳥居など）フレームのインデックス
	VECTOR doorMin_ = { 0.0f, 0.0f, 0.0f };  // 扉開口部の最小ワールド座標
	VECTOR doorMax_ = { 0.0f, 0.0f, 0.0f };  // 扉開口部の最大ワールド座標
	float doorMaxZ_ = 65000.0f;              // ドアのボス部屋側の端（Z座標）
	int doorConstBufHandle_ = -1;            // 扉ポータル用定数バッファハンドル (b6)
	int moonScreen_ = -1;                    // 遮蔽マスク用スクリーン
	int godRayPSHandle_ = -1;                // 光芒用ピクセルシェーダー

	// Mesh_0 ハイト・ディゾルブ用 (b7)
	int dissolveConstBufHandle_ = -1;
	float dissolveThresholdY_ = -600.0f;
	float mesh0MinY_ = -500.0f;
	float mesh0MaxY_ = 4000.0f;

	// ボス部屋周囲の水面描画用
	int waterVSHandle_ = -1;
	int waterPSHandle_ = -1;
	int waterVSConstBufHandle_ = -1;
	int waterPSConstBufHandle_ = -1;
	float waterY_ = -620.0f;

	void MakeMainStage(void);

	// 環境オブジェクト
	void MakeEnvironment(void);

	// 指定したエフェクトリソースと設定で炎エフェクトとポイントライトをセットで配置する
	void AddFlameWithLight(int effectRes, const FlameData& data, std::vector<int>& outHandles);

	// ボス部屋周囲の水面描画
	void DrawBossWater(void);
};