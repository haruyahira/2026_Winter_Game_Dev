#pragma once
#include <vector>

#include <DxLib.h>
#include <EffekseerForDXLib.h>

#include "Object/Common/AutoHandle.h"

class LightManager;
class Moon;

class StageFlameComponent
{
public:
	// エフェクト・順次着火定数
	static constexpr float FLAME_EFFECT_BASE_SCALE = 168.0f;
	static constexpr float IGNITE_INTERVAL_SEC = 0.4f;
	static constexpr size_t PAIR_DIVISOR = 2;
	static constexpr float COLOR_BYTE_MAX = 255.0f;

	// 道中松明の設定定数
	static constexpr int ROAD_TORCH_MAX_INDEX = 31;
	static constexpr int FRAME_NAME_BUF_SIZE = 64;
	static constexpr float ROAD_TORCH_OFFSET_X = 200.0f;
	static constexpr float ROAD_TORCH_OFFSET_Y = 140.0f;
	static constexpr float ROAD_FLAME_SCALE = 1.0f;
	static constexpr COLOR_F ROAD_FLAME_COLOR = { 0.0f, 0.4f, 1.0f, 1.0f };
	static constexpr float ROAD_FLAME_INTENSITY = 2.0f;
	static constexpr float ROAD_FLAME_LIGHT_RANGE = 4100.0f;

	// ボス部屋松明の設定定数
	static constexpr float BOSS_FLAME_SCALE = 10.0f;
	static constexpr COLOR_F BOSS_FLAME_COLOR = { 1.0f, 0.08f, 0.05f, 1.0f };
	static constexpr float BOSS_FLAME_INTENSITY = 3.0f;
	static constexpr float BOSS_FLAME_LIGHT_RANGE = 25000.0f;

	StageFlameComponent(void);
	~StageFlameComponent(void);

	// ステージモデルから松明位置を収集し、初期エリアの炎とライトを構築する
	void Init(int mainModelHandle, LightManager& lightManager, const Moon& moon, bool isInBossArea, bool isDissolveComplete);

	// 順次着火演出の更新
	void Update(LightManager& lightManager);

	// エリア（道中 / ボス部屋）やディゾルブ完了状態に応じて炎とライトを一括更新する
	void RefreshEnvironment(LightManager& lightManager, const Moon& moon, bool isInBossArea, bool isDissolveComplete);

	// ボス部屋の炎を順番に着火する演出を開始する
	void StartBossFlameIgnition(void);

	// 順次着火演出中かどうか
	bool IsIgniting(void) const { return isIgniting_; }

private:
	struct FlameData
	{
		VECTOR pos;         // ワールド座標
		float scale;        // 炎の大きさ倍率（1.0f が基準）
		COLOR_F color;      // 炎とライトの基本色 (0.0f ～ 1.0f)
		float intensity;    // ライトの明るさ倍率
		float lightRange;   // ライトの届く距離
	};

	AutoHandle<DeleteEffekseerEffect> flameEffectRes_;
	std::vector<int> roadFlameHandles_;
	std::vector<int> bossFlameHandles_;

	std::vector<FlameData> roadBlueFlames_;
	std::vector<FlameData> bossRedFlames_;

	size_t nextIgniteIndex_;
	float igniteTimer_;
	bool isIgniting_;

	void CollectRoadFlames(int mainModelHandle);
	void SetupBossFlames(void);
	void AddFlameWithLight(LightManager& lightManager, const FlameData& data, std::vector<int>& outHandles);
	void StopAllHandles(std::vector<int>& handles);
};