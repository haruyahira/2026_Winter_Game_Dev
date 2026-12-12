#include "Stage.h"

#include <functional>
#include <map>
#include <vector>

#include <DxLib.h>
#include <EffekseerForDXLib.h>

#include "Moon.h"
#include "Planet.h"
#include "Water.h"

#include "Manager/Camera.h"
#include "Manager/InputManager.h"
#include "Manager/LightManager.h"
#include "Manager/ResourceManager.h"
#include "Manager/SceneManager.h"
#include "Object/Charactor/Enemy/BossEnemy.h"
#include "Object/Charactor/Enemy/Destroyer.h"
#include "Object/Charactor/Player/Player.h"
#include "Object/Common/Collider.h"
#include "Object/Common/Transform.h"
#include "Object/Components/StageDissolveComponent.h"
#include "Object/Components/StageFlameComponent.h"
#include "Object/Components/StageIntroComponent.h"

Stage::Stage(Player& player, Destroyer& destroyer, BossEnemy& centaur)
	:
	resMng_(ResourceManager::GetInstance()),
	lightManager_(std::make_unique<LightManager>()),
	moon_(std::make_unique<Moon>()),
	water_(std::make_unique<Water>()),
	flameComp_(std::make_unique<StageFlameComponent>()),
	dissolveComp_(std::make_unique<StageDissolveComponent>()),
	introComp_(std::make_unique<StageIntroComponent>()),
	player_(player), destroyer_(destroyer), bossEnemy_(centaur),
	activeName_(NAME::MAIN_PLANET),
	step_(0.0f),
	isPlayerInBossArea_(false),
	isHideCorridor_(false),
	canWarpBossArea_(false),
	doorFrameIdx_(-1),
	mesh0FrameIdx_(-1)
{
}

Stage::~Stage(void)
{
}

void Stage::Init(void)
{
	MakeMainStage();
	step_ = 0.0f;
	canWarpBossArea_ = false;

	// 当たり判定をプレイヤー・ボスに登録
	player_.ClearCollider();
	bossEnemy_.ClearCollider();
	for (const auto& s : planets_)
	{
		player_.AddCollider(s.second->GetTransform().collider);
		bossEnemy_.AddCollider(s.second->GetTransform().collider);
	}

	// 環境光と標準ライトをゼロに
	const COLOR_F zeroColor = GetColorF(0.0f, 0.0f, 0.0f, 1.0f);
	SetGlobalAmbientLight(zeroColor);
	SetLightDifColor(zeroColor);
	SetLightSpcColor(zeroColor);
	SetLightAmbColor(zeroColor);

	int mainModelHandle = -1;
	if (planets_.find(NAME::MAIN_PLANET) != planets_.end())
	{
		mainModelHandle = planets_[NAME::MAIN_PLANET]->GetTransform().modelId;
		doorFrameIdx_ = MV1SearchFrame(mainModelHandle, "Door");
		mesh0FrameIdx_ = MV1SearchFrame(mainModelHandle, "Mesh_0");
	}

	// 各描画オブジェクト・コンポーネントの初期化
	moon_->Init();
	water_->Init();
	dissolveComp_->Init(mainModelHandle, doorFrameIdx_, mesh0FrameIdx_);
	introComp_->Init();

	isPlayerInBossArea_ = (player_.GetTransform().pos.z > BOSS_AREA_BORDER_Z);
	isHideCorridor_ = (player_.GetTransform().pos.z > BOSS_AREA_BORDER_Z + BOSS_AREA_OFFSET_Z);

	// 初期配置からすでにボス部屋内にいる場合（デバッグ開始等）は即座に演出を開始
	if (isPlayerInBossArea_)
	{
		StartBossIntroCutscene();
	}

	moon_->SetIntensity(introComp_->GetMoonIntensity());
	flameComp_->Init(mainModelHandle, *lightManager_, *moon_, isPlayerInBossArea_, dissolveComp_->IsComplete());
	UpdateStageFrameVisibility(isHideCorridor_);
}

void Stage::Update(void)
{
	UpdateEffekseer3D();
	float dt = SceneManager::GetInstance().GetDeltaTime();
	step_ += dt;

	for (const auto& s : planets_)
	{
		s.second->Update();
	}

	// ① 先にFキーワープ判定を行う（BOSS_AREA_BORDER_Z 基準のまま）
	UpdateDoorWarp();

	// ② 途中の道を消す判定（BOSS_AREA_BORDER_Z + BOSS_AREA_OFFSET_Z で調整）
	bool hideCorridor = (player_.GetTransform().pos.z > BOSS_AREA_BORDER_Z + BOSS_AREA_OFFSET_Z);
	if (hideCorridor != isHideCorridor_)
	{
		isHideCorridor_ = hideCorridor;
		UpdateStageFrameVisibility(isHideCorridor_);
	}

	// ③ ボス部屋のエリア判定（BOSS_AREA_BORDER_Z 基準）
	bool inBossArea = (player_.GetTransform().pos.z > BOSS_AREA_BORDER_Z);
	bool areaChanged = (inBossArea != isPlayerInBossArea_);
	if (areaChanged)
	{
		isPlayerInBossArea_ = inBossArea;

		// ボス部屋に入った瞬間に演出開始
		if (isPlayerInBossArea_)
		{
			StartBossIntroCutscene();
		}
	}

	// ④ ディゾルブと開始演出コンポーネントの進行更新
	bool dissolveChanged = dissolveComp_->Update();
	StageIntroComponent::Output introOut = introComp_->Update(
		dt,
		dissolveComp_->IsComplete(),
		flameComp_->IsIgniting()
	);

	if (introOut.shouldStartFlames)
	{
		StartBossFlameIgnition();
	}

	// ⑤ 演出状態に応じたカメラ・プレイヤーロック制御
	if (introOut.isPlaying)
	{
		if (mainCamera.GetMode() != Camera::MODE::FREE)
		{
			mainCamera.ChangeMode(Camera::MODE::FREE);
		}
		mainCamera.SetPos(introOut.camPos);
		mainCamera.SetAngles(introOut.camAngles);
		mainCamera.SetActive(false);
		player_.SetEventLocked(true);
	}
	else if (introOut.justFinished)
	{
		EndBossIntroCutscene();
	}

	// ⑥ 月の色・光量とステージ環境の更新
	moon_->SetIntensity(introOut.moonIntensity);

	if (areaChanged || introOut.isPlaying || introOut.justFinished || (isPlayerInBossArea_ && dissolveChanged))
	{
		flameComp_->RefreshEnvironment(*lightManager_, *moon_, isPlayerInBossArea_, dissolveComp_->IsComplete());
	}

	flameComp_->Update(*lightManager_);
}

bool Stage::IsBossIntroPlaying(void) const
{
	return introComp_->IsPlaying();
}

void Stage::StartBossIntroCutscene(void)
{
	introComp_->Start();
	player_.SetEventLocked(true);
	moon_->SetIntensity(introComp_->GetMoonIntensity());

	// 3キーのカメラ（MODE::FREE）へ切り替え、1段階目座標にセットして固定する
	mainCamera.ChangeMode(Camera::MODE::FREE);
	mainCamera.SetPos(StageIntroComponent::FIRST_CAM_POS);
	mainCamera.SetAngles(StageIntroComponent::FIRST_CAM_ANGLES);
	mainCamera.SetActive(false);

	// まずYディゾルブ演出から開始する
	dissolveComp_->StartDissolve();
}

void Stage::EndBossIntroCutscene(void)
{
	introComp_->Stop();
	player_.SetEventLocked(false);
	moon_->SetIntensity(1.0f);

	// プレイヤーカメラ（MODE::FOLLOW）へ戻して操作を有効化
	mainCamera.ChangeMode(Camera::MODE::FOLLOW);
	mainCamera.SetActive(true);
}

void Stage::Draw(void)
{
	lightManager_->SetReservePS(LIGHT_RESERVE_PS_SLOT);

	// メインステージモデルのハンドルと扉の開閉状態を取得
	int mainModelHandle = -1;
	float doorOpenRatio = 1.0f;
	if (planets_.find(NAME::MAIN_PLANET) != planets_.end())
	{
		mainModelHandle = planets_[NAME::MAIN_PLANET]->GetTransform().modelId;
		if (doorFrameIdx_ != -1)
		{
			bool isVisible = (MV1GetFrameVisible(mainModelHandle, doorFrameIdx_) == TRUE);
			doorOpenRatio = isVisible ? 0.0f : 1.0f;
		}
	}

	// 扉ポータル・ディゾルブ定数バッファを通常ステージ向けにバインド
	dissolveComp_->BindNormalPass(doorOpenRatio, step_);

	SetUseZBuffer3D(TRUE);
	SetWriteZBuffer3D(TRUE);

	int prevDrawMode = GetDrawMode();
	SetDrawMode(DX_DRAWMODE_ANISOTROPIC);

	// Mesh_0 を一旦非表示にして、それ以外の通常ステージを描画
	if (mainModelHandle != -1 && mesh0FrameIdx_ != -1)
	{
		MV1SetFrameVisible(mainModelHandle, mesh0FrameIdx_, FALSE);
	}

	for (const auto& s : planets_)
	{
		s.second->Draw();
	}

	// Mesh_0 だけ二段階ホログラム・ハイトディゾルブ有効で個別描画
	if (planets_.find(NAME::MAIN_PLANET) != planets_.end())
	{
		dissolveComp_->DrawDissolveMesh(*planets_[NAME::MAIN_PLANET], mainModelHandle, mesh0FrameIdx_, step_);
	}

	SetDrawMode(prevDrawMode);
	SetUseVertexShader(-1);
	SetUsePixelShader(-1);

	// ボス部屋周囲の水面を描画（扉が開いているか、ボス部屋内にいる場合のみ）
	bool isDoorOpen = (doorOpenRatio > DOOR_OPEN_THRESHOLD);
	bool canDrawWater = isDoorOpen || (player_.GetTransform().pos.z > BOSS_AREA_BORDER_Z);
	water_->Draw(*lightManager_, step_, canDrawWater);

	// 満月と光芒（ゴッドレイ）の描画
	moon_->Draw(mainModelHandle, doorFrameIdx_, mesh0FrameIdx_, doorOpenRatio, dissolveComp_->GetDoorMaxZ());

	// Effekseerエフェクトの描画
	Effekseer_Sync3DSetting();
	DrawEffekseer3D();

	// 扉の近くにいて、かつボス部屋外にいる場合のみガイド表示
	if (canWarpBossArea_ && !isPlayerInBossArea_)
	{
		unsigned int guideColor = GetColor(GUIDE_TEXT_COLOR[0], GUIDE_TEXT_COLOR[1], GUIDE_TEXT_COLOR[2]);
		DrawString(GUIDE_TEXT_X, GUIDE_TEXT_Y, "[F] ボス部屋へ入る", guideColor);
	}
}

void Stage::ChangeStage(NAME type)
{
	activeName_ = type;
	activePlanet_ = GetPlanet(activeName_);
	step_ = TIME_STAGE_CHANGE;
}

std::weak_ptr<Planet> Stage::GetPlanet(NAME type)
{
	if (planets_.count(type) == 0)
	{
		return nullPlanet;
	}

	return planets_[type];
}

void Stage::StartBossFlameIgnition(void)
{
	flameComp_->StartBossFlameIgnition();
}

void Stage::MakeMainStage(void)
{
	Transform planetTrans;
	planetTrans.SetModel(
		resMng_.LoadModelDuplicate(ResourceManager::SRC::BOSS_STAGE));
	planetTrans.scl = DEFAULT_STAGE_SCALE;
	planetTrans.quaRot = Quaternion();
	planetTrans.pos = AsoUtility::VECTOR_ZERO;

	planetTrans.Update();

	// 半透明判定による貫通・Z書き込みスキップを防止
	MV1SetMaterialDrawBlendModeAll(planetTrans.modelId, DX_BLENDMODE_NOBLEND);
	MV1SetMaterialDrawAlphaTestAll(planetTrans.modelId, TRUE, DX_CMP_GREATER, ALPHA_TEST_REF_VALUE);

	// モデルの自己発光(Emissive)と環境光反射(Ambient)をゼロにして、ライトなしでは真っ暗にする
	const COLOR_F zeroColor = GetColorF(0.0f, 0.0f, 0.0f, 1.0f);
	int matNum = MV1GetMaterialNum(planetTrans.modelId);
	for (int i = 0; i < matNum; ++i)
	{
		MV1SetMaterialEmiColor(planetTrans.modelId, i, zeroColor);
		MV1SetMaterialAmbColor(planetTrans.modelId, i, zeroColor);
	}

	planetTrans.MakeCollider(Collider::TYPE::STAGE);

	NAME name = NAME::MAIN_PLANET;
	std::shared_ptr<Planet> planet =
		std::make_shared<Planet>(
			name, Planet::TYPE::GROUND, planetTrans);
	planet->Init();
	planets_.emplace(name, std::move(planet));
}

void Stage::UpdateStageFrameVisibility(bool isInBossArea)
{
	if (planets_.find(NAME::MAIN_PLANET) == planets_.end())
	{
		return;
	}

	int modelHandle = planets_[NAME::MAIN_PLANET]->GetTransform().modelId;
	int frameNum = MV1GetFrameNum(modelHandle);
	if (frameNum <= 0)
	{
		return;
	}

	// 現在の扉の開閉状態を退避（勝手に閉まらないように維持する）
	bool isDoorVisible = true;
	if (doorFrameIdx_ != -1)
	{
		isDoorVisible = (MV1GetFrameVisible(modelHandle, doorFrameIdx_) == TRUE);
	}

	// 道中にいる時は全フレームを表示に戻す
	if (!isInBossArea)
	{
		for (int i = 0; i < frameNum; ++i)
		{
			MV1SetFrameVisible(modelHandle, i, TRUE);
		}
		if (doorFrameIdx_ != -1)
		{
			MV1SetFrameVisible(modelHandle, doorFrameIdx_, isDoorVisible ? TRUE : FALSE);
		}
		return;
	}

	// ボス部屋にいる時：残すフレーム（自身・親階層・子階層）をマークする
	std::vector<bool> keepFrame(frameNum, false);

	std::function<void(int)> markDescendants = [&](int idx)
		{
			if (idx < 0 || idx >= frameNum) return;
			keepFrame[idx] = true;
			int childNum = MV1GetFrameChildNum(modelHandle, idx);
			for (int c = 0; c < childNum; ++c)
			{
				markDescendants(MV1GetFrameChild(modelHandle, idx, c));
			}
		};

	const char* keepNames[] = {
		"Mesh_0",
		"立方体.001",
		"Door",
		"Door_Wall",
		"Right_Wall.001"
	};

	for (const char* name : keepNames)
	{
		int targetIdx = MV1SearchFrame(modelHandle, name);
		if (targetIdx >= 0 && targetIdx < frameNum)
		{
			markDescendants(targetIdx);

			int parentIdx = MV1GetFrameParent(modelHandle, targetIdx);
			while (parentIdx >= 0 && parentIdx < frameNum)
			{
				keepFrame[parentIdx] = true;
				parentIdx = MV1GetFrameParent(modelHandle, parentIdx);
			}
		}
	}

	// マークされたフレームのみ表示し、通路側のフレームはすべて非表示にする
	for (int i = 0; i < frameNum; ++i)
	{
		MV1SetFrameVisible(modelHandle, i, keepFrame[i] ? TRUE : FALSE);
	}

	// Doorの開閉状態を元通りに復元
	if (doorFrameIdx_ != -1)
	{
		MV1SetFrameVisible(modelHandle, doorFrameIdx_, isDoorVisible ? TRUE : FALSE);
	}
}

void Stage::UpdateDoorWarp(void)
{
	canWarpBossArea_ = false;

	VECTOR playerPos = player_.GetTransform().pos;

	// ボス部屋内（BOSS_AREA_BORDER_Z より大きい）にいる場合は何もしない
	if (isPlayerInBossArea_ || playerPos.z > BOSS_AREA_BORDER_Z)
	{
		return;
	}

	// 通路側から境界（BOSS_AREA_BORDER_Z）までの距離を計算
	float distToDoor = BOSS_AREA_BORDER_Z - playerPos.z;

	// 境界の手前 DOOR_WARP_DISTANCE 以内にいるか判定
	if (distToDoor < 0.0f || distToDoor > DOOR_WARP_DISTANCE)
	{
		return;
	}

	canWarpBossArea_ = true;

	// Fキーが押されたら座標だけ移動する（エリア切り替えは Update() に任せる）
	if (InputManager::GetInstance().IsTrgDown(KEY_INPUT_F))
	{
		VECTOR warpPos = playerPos;
		warpPos.y = Player::INIT_POSITION.y;
		warpPos.z = BOSS_WARP_POS_Z;
		player_.SetPos(warpPos);

		canWarpBossArea_ = false;
	}
}

void Stage::SetWaterBeamReflection(bool isActive, const VECTOR& startPos, const VECTOR& endPos, float intensity)
{
	if (water_)
	{
		water_->SetBeamReflection(isActive, startPos, endPos, intensity);
	}
}