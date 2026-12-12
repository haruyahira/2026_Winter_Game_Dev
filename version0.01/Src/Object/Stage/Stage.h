#pragma once
#include <map>
#include <memory>
#include <vector>

#include <DxLib.h>

#include "Object/Common/Transform.h"
#include "Utility/AsoUtility.h"

class BossEnemy;
class Destroyer;
class LightManager;
class Moon;
class Planet;
class Player;
class ResourceManager;
class Skull;
class StageDissolveComponent;
class StageFlameComponent;
class StageIntroComponent;
class Water;

class Stage
{
public:
	// ステージの切り替え間隔
	static constexpr float TIME_STAGE_CHANGE = 1.0f;

	// ボス部屋判定の境界Z座標（これより大きい場合はボス部屋内とみなす）
	static constexpr float BOSS_AREA_BORDER_Z = 78100.0f;
	static constexpr float BOSS_AREA_OFFSET_Z = 130.0f;

	// 扉のワープ有効距離とワープ先Z座標
	static constexpr float DOOR_WARP_DISTANCE = 500.0f;
	static constexpr float BOSS_WARP_POS_Z = 79200.0f;

	// シェーダー・描画定数
	static constexpr int LIGHT_RESERVE_PS_SLOT = 5;
	static constexpr float DOOR_OPEN_THRESHOLD = 0.5f;
	static constexpr int ALPHA_TEST_REF_VALUE = 128;
	static constexpr VECTOR DEFAULT_STAGE_SCALE = { 1.0f, 1.0f, 1.0f };

	// ガイドUI座標・色
	static constexpr int GUIDE_TEXT_X = 880;
	static constexpr int GUIDE_TEXT_Y = 620;
	static constexpr int GUIDE_TEXT_COLOR[3] = { 255, 255, 255 };

	// ステージ名
	enum class NAME
	{
		MAIN_PLANET,
		BOSS_STAGE,
	};

	Stage(Player& player, Destroyer& destroyer, BossEnemy& centaur);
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

	// ボス部屋進入演出中かどうか
	bool IsBossIntroPlaying(void) const;

	// ゾルトラークのビーム情報を水面に反映する
	void SetWaterBeamReflection(
		bool isActive, const VECTOR& startPos,
		const VECTOR& endPos, float intensity = 1.0f);

private:
	ResourceManager& resMng_;
	std::unique_ptr<LightManager> lightManager_;
	std::unique_ptr<Moon> moon_;
	std::unique_ptr<Water> water_;
	std::unique_ptr<StageFlameComponent> flameComp_;
	std::unique_ptr<StageDissolveComponent> dissolveComp_;
	std::unique_ptr<StageIntroComponent> introComp_;

	Player& player_;
	Destroyer& destroyer_;
	BossEnemy& bossEnemy_;

	NAME activeName_;
	std::weak_ptr<Planet> activePlanet_;

	std::map<NAME, std::shared_ptr<Planet>> planets_;
	std::vector<std::shared_ptr<Skull>> skulls_;
	std::shared_ptr<Planet> nullPlanet = nullptr;

	float step_;
	bool isPlayerInBossArea_;
	bool isHideCorridor_;
	bool canWarpBossArea_;

	int doorFrameIdx_;
	int mesh0FrameIdx_;

	void MakeMainStage(void);
	void UpdateStageFrameVisibility(bool isInBossArea);
	void UpdateDoorWarp(void);
	void StartBossIntroCutscene(void);
	void EndBossIntroCutscene(void);
};