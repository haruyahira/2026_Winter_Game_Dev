#include <vector>
#include <map>
#include <algorithm>
#include <functional>
#include <DxLib.h>
#include <EffekseerForDXLib.h>
#include "../Utility/AsoUtility.h"
#include "../Manager/SceneManager.h"
#include "../Manager/ResourceManager.h"
#include "../Manager/LightManager.h"
#include "Charactor/Player/Player.h"
#include "Charactor/Enemy/BossEnemy.h"
#include "Common/Collider.h"
#include "Common/Transform.h"
#include "../Application.h"
#include "Destroyer.h"
#include "Planet.h"
#include "Skull.h"
#include "Stage.h"

Stage::Stage(Player& player, Destroyer& destroyer, BossEnemy& centaur)
	:
	resMng_(ResourceManager::GetInstance()),
	player_(player), destroyer_(destroyer), bossEnemy_(centaur)
	, moonWorldPos_(DEFAULT_MOON_POS)
{
	activeName_ = NAME::MAIN_PLANET;
	step_ = 0.0f;

	lightManager_ = new LightManager();
	flameEffectRes_ = -1;
	redFlameEffectRes_ = -1;
	nextIgniteIndex_ = 0;
	igniteTimer_ = 0.0f;
	isIgniting_ = false;

	moonPSHandle_ = -1;
	moonDummyTex_ = -1;
	doorFrameIdx_ = -1;
	mesh0FrameIdx_ = -1;
	doorMin_ = { 0.0f, 0.0f, 0.0f };
	doorMax_ = { 0.0f, 0.0f, 0.0f };
	doorMaxZ_ = 65000.0f;
	doorConstBufHandle_ = -1;
	moonScreen_ = -1;
	godRayPSHandle_ = -1;

	dissolveConstBufHandle_ = -1;
	dissolveThresholdY_ = 2.0f; // 0.0～2.0 の二段階進行度として使用
	mesh0MinY_ = -500.0f;
	mesh0MaxY_ = 4000.0f;

	waterVSHandle_ = -1;
	waterPSHandle_ = -1;
	waterVSConstBufHandle_ = -1;
	waterPSConstBufHandle_ = -1;
	waterY_ = -620.0f;
}

Stage::~Stage(void)
{
	delete lightManager_;

	planets_.clear();

	for (int handle : flamePlayingHandles_)
	{
		StopEffekseer3DEffect(handle);
	}
	flamePlayingHandles_.clear();

	for (int handle : bossFlamePlayingHandles_)
	{
		StopEffekseer3DEffect(handle);
	}
	bossFlamePlayingHandles_.clear();

	if (flameEffectRes_ != -1)
	{
		DeleteEffekseerEffect(flameEffectRes_);
	}

	if (redFlameEffectRes_ != -1)
	{
		DeleteEffekseerEffect(redFlameEffectRes_);
	}

	if (moonPSHandle_ != -1)
	{
		DeleteShader(moonPSHandle_);
	}

	if (godRayPSHandle_ != -1)
	{
		DeleteShader(godRayPSHandle_);
	}

	if (moonDummyTex_ != -1)
	{
		DeleteGraph(moonDummyTex_);
	}

	if (moonScreen_ != -1)
	{
		DeleteGraph(moonScreen_);
	}

	if (doorConstBufHandle_ != -1)
	{
		DeleteShaderConstantBuffer(doorConstBufHandle_);
	}

	if (dissolveConstBufHandle_ != -1)
	{
		DeleteShaderConstantBuffer(dissolveConstBufHandle_);
	}

	if (waterVSHandle_ != -1)
	{
		DeleteShader(waterVSHandle_);
	}

	if (waterPSHandle_ != -1)
	{
		DeleteShader(waterPSHandle_);
	}

	if (waterVSConstBufHandle_ != -1)
	{
		DeleteShaderConstantBuffer(waterVSConstBufHandle_);
	}

	if (waterPSConstBufHandle_ != -1)
	{
		DeleteShaderConstantBuffer(waterPSConstBufHandle_);
	}
}

void Stage::Init(void)
{
	MakeMainStage();
	step_ = 0.0f;

	// 当たり判定をプレイヤー・ボスに登録
	player_.ClearCollider();
	bossEnemy_.ClearCollider();
	for (const auto& s : planets_)
	{
		player_.AddCollider(s.second->GetTransform().collider);
		bossEnemy_.AddCollider(s.second->GetTransform().collider);
	}

	// 環境光と標準ライトをゼロに
	SetGlobalAmbientLight(GetColorF(0.0f, 0.0f, 0.0f, 1.0f));
	SetLightDifColor(GetColorF(0.0f, 0.0f, 0.0f, 1.0f));
	SetLightSpcColor(GetColorF(0.0f, 0.0f, 0.0f, 1.0f));
	SetLightAmbColor(GetColorF(0.0f, 0.0f, 0.0f, 1.0f));

	// 同じエフェクトモデルを道中用・ボス部屋用で別リソースとして読み込む
	flameEffectRes_ = LoadEffekseerEffect("Data/Effect/BlueFlame/BlueFlame.efkefc", 168.0f);
	redFlameEffectRes_ = LoadEffekseerEffect("Data/Effect/BlueFlame/BlueFlame.efkefc", 168.0f);

	// 月・光芒用ピクセルシェーダーの読み込み
	moonPSHandle_ = LoadPixelShader((Application::PATH_SHADER + "MoonPS.cso").c_str());
	godRayPSHandle_ = LoadPixelShader((Application::PATH_SHADER + "GodRayPS.cso").c_str());
	moonDummyTex_ = MakeGraph(1, 1);
	FillGraph(moonDummyTex_, 255, 255, 255);

	// 水面用頂点・ピクセルシェーダーの読み込み
	waterVSHandle_ = LoadVertexShader((Application::PATH_SHADER + "WaterVS.cso").c_str());
	waterPSHandle_ = LoadPixelShader((Application::PATH_SHADER + "WaterPS.cso").c_str());

	// 遮蔽マスク描画用スクリーン作成
	int screenW = 0, screenH = 0;
	GetDrawScreenSize(&screenW, &screenH);
	moonScreen_ = MakeScreen(screenW, screenH, FALSE);

	// 扉ポータル用定数バッファ作成 (b6スロット用)
	doorConstBufHandle_ = CreateShaderConstantBuffer(sizeof(FLOAT4) * 2);

	// ディゾルブ用定数バッファ作成 (b7スロット用)
	dissolveConstBufHandle_ = CreateShaderConstantBuffer(sizeof(FLOAT4) * 2);

	// 水面用定数バッファ作成 (VS: b4 / PS: b6)
	waterVSConstBufHandle_ = CreateShaderConstantBuffer(sizeof(MATRIX));
	waterPSConstBufHandle_ = CreateShaderConstantBuffer(sizeof(FLOAT4) * 3);

	// "Door" と "Mesh_0"（鳥居等）のインデックスおよび扉の3D開口部AABBを取得
	if (planets_.find(NAME::MAIN_PLANET) != planets_.end())
	{
		int modelHandle = planets_[NAME::MAIN_PLANET]->GetTransform().modelId;
		doorFrameIdx_ = MV1SearchFrame(modelHandle, "Door");
		mesh0FrameIdx_ = MV1SearchFrame(modelHandle, "Mesh_0");

		if (doorFrameIdx_ != -1)
		{
			VECTOR foundMin = VGet(1.0e9f, 1.0e9f, 1.0e9f);
			VECTOR foundMax = VGet(-1.0e9f, -1.0e9f, -1.0e9f);
			bool hasMesh = false;

			std::function<void(int)> findDoorBounds = [&](int frameIdx)
				{
					MATRIX worldMat = MV1GetFrameLocalWorldMatrix(modelHandle, frameIdx);
					int meshNum = MV1GetFrameMeshNum(modelHandle, frameIdx);
					for (int m = 0; m < meshNum; ++m)
					{
						int meshIdx = MV1GetFrameMesh(modelHandle, frameIdx, m);
						VECTOR minLocal = MV1GetMeshMinPosition(modelHandle, meshIdx);
						VECTOR maxLocal = MV1GetMeshMaxPosition(modelHandle, meshIdx);

						for (int ix = 0; ix < 2; ++ix)
						{
							for (int iy = 0; iy < 2; ++iy)
							{
								for (int iz = 0; iz < 2; ++iz)
								{
									VECTOR corner = VGet(
										ix ? maxLocal.x : minLocal.x,
										iy ? maxLocal.y : minLocal.y,
										iz ? maxLocal.z : minLocal.z
									);
									VECTOR w = VTransform(corner, worldMat);
									foundMin.x = (std::min)(foundMin.x, w.x);
									foundMin.y = (std::min)(foundMin.y, w.y);
									foundMin.z = (std::min)(foundMin.z, w.z);
									foundMax.x = (std::max)(foundMax.x, w.x);
									foundMax.y = (std::max)(foundMax.y, w.y);
									foundMax.z = (std::max)(foundMax.z, w.z);
								}
							}
						}
						hasMesh = true;
					}

					int childNum = MV1GetFrameChildNum(modelHandle, frameIdx);
					for (int c = 0; c < childNum; ++c)
					{
						findDoorBounds(MV1GetFrameChild(modelHandle, frameIdx, c));
					}
				};

			findDoorBounds(doorFrameIdx_);
			if (hasMesh)
			{
				doorMin_ = foundMin;
				doorMax_ = foundMax;
				doorMaxZ_ = foundMax.z;
			}
		}

		// Mesh_0 のワールドY座標範囲を取得
		if (mesh0FrameIdx_ != -1)
		{
			float foundMinY = 1.0e9f;
			float foundMaxY = -1.0e9f;
			bool hasMesh0 = false;

			std::function<void(int)> findMesh0Bounds = [&](int frameIdx)
				{
					MATRIX worldMat = MV1GetFrameLocalWorldMatrix(modelHandle, frameIdx);
					int meshNum = MV1GetFrameMeshNum(modelHandle, frameIdx);
					for (int m = 0; m < meshNum; ++m)
					{
						int meshIdx = MV1GetFrameMesh(modelHandle, frameIdx, m);
						VECTOR minLocal = MV1GetMeshMinPosition(modelHandle, meshIdx);
						VECTOR maxLocal = MV1GetMeshMaxPosition(modelHandle, meshIdx);

						for (int ix = 0; ix < 2; ++ix)
						{
							for (int iy = 0; iy < 2; ++iy)
							{
								for (int iz = 0; iz < 2; ++iz)
								{
									VECTOR corner = VGet(
										ix ? maxLocal.x : minLocal.x,
										iy ? maxLocal.y : minLocal.y,
										iz ? maxLocal.z : minLocal.z
									);
									VECTOR w = VTransform(corner, worldMat);
									foundMinY = (std::min)(foundMinY, w.y);
									foundMaxY = (std::max)(foundMaxY, w.y);
								}
							}
						}
						hasMesh0 = true;
					}

					int childNum = MV1GetFrameChildNum(modelHandle, frameIdx);
					for (int c = 0; c < childNum; ++c)
					{
						findMesh0Bounds(MV1GetFrameChild(modelHandle, frameIdx, c));
					}
				};

			findMesh0Bounds(mesh0FrameIdx_);
			if (hasMesh0)
			{
				mesh0MinY_ = foundMinY;
				mesh0MaxY_ = foundMaxY;
			}

			// 0.0f = 未出現状態から開始
			//dissolveThresholdY_ = 0.0f;
		}
	}

	// ライトマネージャーの初期化
	lightManager_->Clear();

	// 合体モデル内の「ボス部屋の中心座標」
	VECTOR bossAreaPos = { 4000.0f, -490.0f, 72400.0f };

	// ボスステージ用のポイントライト
	lightManager_->AddPointLight(
		moonWorldPos_,
		MOON_LIGHT_RANGE,
		MOON_LIGHT_COLOR
	);

	// 月光が地面・空気中で反射した照り返し
	lightManager_->AddPointLight(
		{ bossAreaPos.x, bossAreaPos.y + MOON_BOUNCE_HEIGHT_OFFSET, bossAreaPos.z },
		MOON_BOUNCE_LIGHT_RANGE,
		MOON_BOUNCE_LIGHT_COLOR
	);

	// 1. 道中ステージの松明エフェクト＆ポイントライト（青い炎）
	if (planets_.find(NAME::MAIN_PLANET) != planets_.end())
	{
		int modelHandle = planets_[NAME::MAIN_PLANET]->GetTransform().modelId;

		for (int i = 0; i <= 31; ++i)
		{
			char frameName[64];
			if (i == 0)
			{
				sprintf_s(frameName, "Wall_Torch");
			}
			else
			{
				sprintf_s(frameName, "Wall_Torch.%03d", i);
			}

			int frameIndex = MV1SearchFrame(modelHandle, frameName);
			if (frameIndex != -1)
			{
				VECTOR torchPos = MV1GetFramePosition(modelHandle, frameIndex);
				if (torchPos.x > 0.0f)
				{
					torchPos.x -= 200.0f;
				}
				else
				{
					torchPos.x += 200.0f;
				}
				torchPos.y += 140.0f;

				FlameData blueTorch = {
					torchPos,
					1.0f,                                   // 大きさ 1.0倍
					GetColorF(0.0f, 0.4f, 1.0f, 1.0f),      // 青色
					2.0f,                                   // ライト明るさ
					4100.0f                                 // ライト範囲
				};
				AddFlameWithLight(flameEffectRes_, blueTorch, flamePlayingHandles_);
			}
		}
	}

	// 2. ボス部屋の赤い炎リスト（行を追加すれば複数配置可能）
	const COLOR_F crimsonRed = GetColorF(1.0f, 0.08f, 0.05f, 1.0f); // 深紅

	bossRedFlames_ = {
		// { ワールド座標, 大きさ倍率, 色, ライト明るさ, ライト範囲 }
		{ { -15575.0f, 4210.0f, 100600.0f }, 10.0f, crimsonRed, 3.0f, 25000.0f },
		{ { -21380.0f, 4210.0f, 110500.0f }, 10.0f, crimsonRed, 3.0f, 25000.0f },
		{ { -21320.0f, 4210.0f, 123900.0f }, 10.0f, crimsonRed, 3.0f, 25000.0f },
		{ { -15570.0f, 4210.0f, 132550.0f }, 10.0f, crimsonRed, 3.0f, 25000.0f },
		{ { -200.0f,   4210.0f, 137400.0f }, 10.0f, crimsonRed, 3.0f, 25000.0f },
		{ { 15275.0f,  4210.0f, 100600.0f }, 10.0f, crimsonRed, 3.0f, 25000.0f },
		{ { 21000.0f,  4210.0f, 110500.0f }, 10.0f, crimsonRed, 3.0f, 25000.0f },
		{ { 21020.0f,  4210.0f, 123900.0f }, 10.0f, crimsonRed, 3.0f, 25000.0f },
		{ { 15270.0f,  4210.0f, 132550.0f }, 10.0f, crimsonRed, 3.0f, 25000.0f },
	};

	nextIgniteIndex_ = 0;
	igniteTimer_ = 0.0f;
	isIgniting_ = false;

	// ボス部屋用のリソースと管理リストで配置する
	for (const auto& flame : bossRedFlames_)
	{
		AddFlameWithLight(redFlameEffectRes_, flame, bossFlamePlayingHandles_);
	}

	// ライトを一括でGPUに転送
	lightManager_->UpdateBuffer();
}

void Stage::Update(void)
{
	UpdateEffekseer3D();

	// ホログラムの走査線・明滅アニメーション時間を進める
	step_ += 1.0f / 60.0f;

	for (const auto& s : planets_)
	{
		s.second->Update();
	}

	// ボス部屋の炎を1つずつ着火させる演出の更新
	if (isIgniting_ && nextIgniteIndex_ < bossRedFlames_.size())
	{
		igniteTimer_ += 1.0f / 60.0f;
		const float igniteInterval = 0.4f; // 0.4秒ごとに1つずつ着火

		if (igniteTimer_ >= igniteInterval)
		{
			igniteTimer_ = 0.0f;

			AddFlameWithLight(redFlameEffectRes_, bossRedFlames_[nextIgniteIndex_], bossFlamePlayingHandles_);
			lightManager_->UpdateBuffer();

			nextIgniteIndex_++;
			if (nextIgniteIndex_ >= bossRedFlames_.size())
			{
				isIgniting_ = false;
			}
		}
	}

	// 第1段階（0.0～1.0：ホログラム出現）と第2段階（1.0～2.0：色付け）でスピードを分ける
	const float phase1Speed = 0.008f;  // 第1段階の速さ
	const float phase2Speed = 0.0068f; // 第2段階の速さ

	float currentSpeed = (dissolveThresholdY_ < 1.0f) ? phase1Speed : phase2Speed;

	if (CheckHitKey(KEY_INPUT_UP))
	{
		dissolveThresholdY_ += currentSpeed;
	}
	if (CheckHitKey(KEY_INPUT_DOWN))
	{
		dissolveThresholdY_ -= currentSpeed;
	}
	if (CheckHitKey(KEY_INPUT_RETURN))
	{
		dissolveThresholdY_ = 0.0f;
	}

	dissolveThresholdY_ = std::clamp(dissolveThresholdY_, 0.0f, 2.0f);
}

void Stage::Draw(void)
{
	// 3Dステージの描画
	lightManager_->SetReservePS(5);

	// 扉の開閉（存在）状態を判定
	float doorOpenRatio = 1.0f;
	if (doorFrameIdx_ != -1 && planets_.find(NAME::MAIN_PLANET) != planets_.end())
	{
		int modelHandle = planets_[NAME::MAIN_PLANET]->GetTransform().modelId;
		bool isVisible = (MV1GetFrameVisible(modelHandle, doorFrameIdx_) == TRUE);
		doorOpenRatio = isVisible ? 0.0f : 1.0f;
	}

	// 扉ポータル用定数バッファを更新してスロット b6 にバインド
	if (doorConstBufHandle_ != -1)
	{
		FLOAT4* pBuf = static_cast<FLOAT4*>(GetBufferShaderConstantBuffer(doorConstBufHandle_));
		if (pBuf != nullptr)
		{
			pBuf[0] = FLOAT4{ doorMin_.x, doorMin_.y, doorMin_.z, doorOpenRatio };
			pBuf[1] = FLOAT4{ doorMax_.x, doorMax_.y, 120.0f, 0.0f };
			UpdateShaderConstantBuffer(doorConstBufHandle_);
			SetShaderConstantBuffer(doorConstBufHandle_, DX_SHADERTYPE_PIXEL, 6);
		}
	}

	// 二段階のY座標を計算
	const float startY = mesh0MinY_ - 120.0f;
	const float endY = mesh0MaxY_ + 250.0f;

	// 第1段階：進行度 0.0～1.0 でホログラムが床から天井まで出現
	float holoProgress = std::clamp(dissolveThresholdY_ / 1.0f, 0.0f, 1.0f);
	// 第2段階：進行度 0.9～2.0 で本来の色が床から天井まで塗られていく
	float solidProgress = std::clamp((dissolveThresholdY_ - 0.9f) / 1.1f, 0.0f, 1.0f);

	float currentHoloY = startY + (endY - startY) * holoProgress;
	float currentSolidY = startY + (endY - startY) * solidProgress;

	// 通常ステージ描画時はディゾルブ無効 (z=0.0f) にしてスロット b7 にバインド
	if (dissolveConstBufHandle_ != -1)
	{
		FLOAT4* pDissolve = static_cast<FLOAT4*>(GetBufferShaderConstantBuffer(dissolveConstBufHandle_));
		if (pDissolve != nullptr)
		{
			pDissolve[0] = FLOAT4{ currentHoloY, currentSolidY, 0.0f, step_ };
			pDissolve[1] = FLOAT4{ 0.25f, 0.85f, 1.0f, 2.5f };
			UpdateShaderConstantBuffer(dissolveConstBufHandle_);
			SetShaderConstantBuffer(dissolveConstBufHandle_, DX_SHADERTYPE_PIXEL, 7);
		}
	}

	SetUseZBuffer3D(TRUE);
	SetWriteZBuffer3D(TRUE);

	// Mesh_0 を一旦非表示にして、それ以外の通常ステージを描画
	int mainModelHandle = -1;
	if (mesh0FrameIdx_ != -1 && planets_.find(NAME::MAIN_PLANET) != planets_.end())
	{
		mainModelHandle = planets_[NAME::MAIN_PLANET]->GetTransform().modelId;
		MV1SetFrameVisible(mainModelHandle, mesh0FrameIdx_, FALSE);
	}

	for (const auto& s : planets_)
	{
		s.second->Draw();
	}

	// Mesh_0 だけ二段階ホログラム・ハイトディゾルブ有効 (z=1.0f) で個別描画
	if (mainModelHandle != -1 && dissolveConstBufHandle_ != -1)
	{
		FLOAT4* pDissolve = static_cast<FLOAT4*>(GetBufferShaderConstantBuffer(dissolveConstBufHandle_));
		if (pDissolve != nullptr)
		{
			// [0]: x=ホログラム高さ, y=実体化(色付き)高さ, z=有効(1.0), w=アニメーション時間
			pDissolve[0] = FLOAT4{ currentHoloY, currentSolidY, 1.0f, step_ };
			// [1]: rgb=シアンブルー発光色, a=発光強度
			pDissolve[1] = FLOAT4{ 0.25f, 0.85f, 1.0f, 2.5f };
			UpdateShaderConstantBuffer(dissolveConstBufHandle_);
			SetShaderConstantBuffer(dissolveConstBufHandle_, DX_SHADERTYPE_PIXEL, 7);
		}

		// ホログラムの裏面が透けないよう両面描画にする
		int meshNum = MV1GetMeshNum(mainModelHandle);
		std::vector<int> prevCullings(meshNum);
		for (int i = 0; i < meshNum; ++i)
		{
			prevCullings[i] = MV1GetMeshBackCulling(mainModelHandle, i);
			MV1SetMeshBackCulling(mainModelHandle, i, DX_CULLING_NONE);
		}

		MV1SetFrameVisible(mainModelHandle, mesh0FrameIdx_, TRUE);
		planets_[NAME::MAIN_PLANET]->DrawFrame(mesh0FrameIdx_);

		// カリング設定を元に戻す
		for (int i = 0; i < meshNum; ++i)
		{
			MV1SetMeshBackCulling(mainModelHandle, i, prevCullings[i]);
		}

		// 他に影響しないようディゾルブ無効に戻す
		if (pDissolve != nullptr)
		{
			pDissolve[0].z = 0.0f;
			UpdateShaderConstantBuffer(dissolveConstBufHandle_);
		}
	}

	SetUseVertexShader(-1);
	SetUsePixelShader(-1);

	// ボス部屋周囲の水面を描画（地形描画直後・月やエフェクト描画前）
	DrawBossWater();

	// 満月と光芒（ゴッドレイ）の描画（ボス部屋内限定・DoorとMesh_0で遮蔽）
	VECTOR camPos = GetCameraPosition();

	bool canSeeMoon = (doorOpenRatio > 0.01f) || (camPos.z > doorMaxZ_ + 50.0f);

	if (moonPSHandle_ != -1 && moonScreen_ != -1 && canSeeMoon)
	{
		float roomFade = (doorOpenRatio > 0.01f)
			? 1.0f
			: std::clamp((camPos.z - (doorMaxZ_ + 50.0f)) / 1200.0f, 0.0f, 1.0f);

		VECTOR subVec = VSub(moonWorldPos_, camPos);
		float actualDist = VSize(subVec);
		VECTOR dirToMoon = VNorm(subVec);
		VECTOR moonPos = VAdd(camPos, VScale(dirToMoon, 15000.0f));

		int screenW = 0, screenH = 0;
		GetDrawScreenSize(&screenW, &screenH);
		float fov = GetCameraFov();
		float safeDist = (actualDist > 1000.0f) ? actualDist : 1000.0f;

		float worldRadius = 9000.0f;
		float drawRadius = (worldRadius / (safeDist * tanf(fov * 0.5f))) * (screenH * 0.5f);

		VECTOR screenPos = ConvWorldPosToScreenPos(moonPos);

		if (screenPos.z > 0.0f && screenPos.z < 1.0f)
		{
			int prevScreen = GetDrawScreen();
			VECTOR camTarget = GetCameraTarget();
			float camNear = GetCameraNear();
			float camFar = GetCameraFar();

			SetDrawScreen(moonScreen_);
			ClearDrawScreen();
			ClearDrawScreenZBuffer();
			DrawBox(0, 0, screenW, screenH, GetColor(0, 0, 0), TRUE);

			float left = screenPos.x - drawRadius;
			float right = screenPos.x + drawRadius;
			float top = screenPos.y - drawRadius;
			float bottom = screenPos.y + drawRadius;

			VERTEX2DSHADER v[6] = {};
			COLOR_U8 white = GetColorU8(255, 255, 255, 255);
			COLOR_U8 zero = GetColorU8(0, 0, 0, 0);

			for (int i = 0; i < 6; ++i)
			{
				v[i].rhw = 1.0f;
				v[i].dif = white;
				v[i].spc = zero;
			}

			v[0].pos = VGet(left, top, 0.0f); v[0].u = 0.0f; v[0].v = 0.0f;
			v[1].pos = VGet(right, top, 0.0f); v[1].u = 1.0f; v[1].v = 0.0f;
			v[2].pos = VGet(left, bottom, 0.0f); v[2].u = 0.0f; v[2].v = 1.0f;

			v[3].pos = VGet(right, top, 0.0f); v[3].u = 1.0f; v[3].v = 0.0f;
			v[4].pos = VGet(right, bottom, 0.0f); v[4].u = 1.0f; v[4].v = 1.0f;
			v[5].pos = VGet(left, bottom, 0.0f); v[5].u = 0.0f; v[5].v = 1.0f;

			SetUseZBuffer3D(FALSE);
			SetWriteZBuffer3D(FALSE);
			SetDrawBlendMode(DX_BLENDMODE_ADD, 255);

			SetUseTextureToShader(0, -1);
			SetUsePixelShader(moonPSHandle_);

			SetPSConstF(0, FLOAT4{ 1.0f, 0.90f, 0.65f, 1.45f * roomFade });

			DrawPolygon2DToShader(v, 2);
			SetUsePixelShader(-1);

			// "Door" と "Mesh_0"（鳥居等）を真っ黒(RGB=0)で上書きして遮蔽
			if (planets_.find(NAME::MAIN_PLANET) != planets_.end())
			{
				int modelHandle = planets_[NAME::MAIN_PLANET]->GetTransform().modelId;

				SetCameraNearFar(camNear, camFar);
				SetCameraPositionAndTarget_UpVecY(camPos, camTarget);
				SetupCamera_Perspective(fov);

				SetUseZBuffer3D(TRUE);
				SetWriteZBuffer3D(TRUE);
				SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

				MV1SetUseOrigShader(FALSE);
				SetUseVertexShader(-1);
				SetUsePixelShader(-1);
				SetUseLighting(TRUE);
				SetLightEnable(FALSE);
				SetGlobalAmbientLight(GetColorF(0.0f, 0.0f, 0.0f, 1.0f));

				if (doorFrameIdx_ != -1)
				{
					MV1DrawFrame(modelHandle, doorFrameIdx_);
				}
				if (mesh0FrameIdx_ != -1)
				{
					MV1DrawFrame(modelHandle, mesh0FrameIdx_);
				}

				SetLightEnable(TRUE);
				MV1SetUseOrigShader(TRUE);
			}

			SetDrawScreen(prevScreen);
			SetCameraNearFar(camNear, camFar);
			SetCameraPositionAndTarget_UpVecY(camPos, camTarget);
			SetupCamera_Perspective(fov);

			SetUseZBuffer3D(FALSE);
			SetWriteZBuffer3D(FALSE);
			SetDrawBlendMode(DX_BLENDMODE_ADD, 255);

			DrawGraph(0, 0, moonScreen_, FALSE);

			if (godRayPSHandle_ != -1)
			{
				int texW = 0, texH = 0;
				GetGraphTextureSize(moonScreen_, &texW, &texH);
				float sw = static_cast<float>(screenW);
				float sh = static_cast<float>(screenH);
				float uvMaxX = (texW > 0) ? (sw / static_cast<float>(texW)) : 1.0f;
				float uvMaxY = (texH > 0) ? (sh / static_cast<float>(texH)) : 1.0f;

				VERTEX2DSHADER gv[6] = {};
				for (int i = 0; i < 6; ++i)
				{
					gv[i].rhw = 1.0f;
					gv[i].dif = white;
					gv[i].spc = zero;
				}

				gv[0].pos = VGet(0.0f, 0.0f, 0.0f); gv[0].u = 0.0f;   gv[0].v = 0.0f;
				gv[1].pos = VGet(sw, 0.0f, 0.0f); gv[1].u = uvMaxX; gv[1].v = 0.0f;
				gv[2].pos = VGet(0.0f, sh, 0.0f); gv[2].u = 0.0f;   gv[2].v = uvMaxY;

				gv[3].pos = VGet(sw, 0.0f, 0.0f); gv[3].u = uvMaxX; gv[3].v = 0.0f;
				gv[4].pos = VGet(sw, sh, 0.0f); gv[4].u = uvMaxX; gv[4].v = uvMaxY;
				gv[5].pos = VGet(0.0f, sh, 0.0f); gv[5].u = 0.0f;   gv[5].v = uvMaxY;

				float moonU = (screenPos.x / sw) * uvMaxX;
				float moonV = (screenPos.y / sh) * uvMaxY;

				SetUseTextureToShader(0, moonScreen_);
				SetUsePixelShader(godRayPSHandle_);

				SetPSConstF(0, FLOAT4{ moonU, moonV, 0.96f, 0.085f });
				SetPSConstF(1, FLOAT4{ 0.965f, 1.10f * roomFade, uvMaxX, uvMaxY });

				DrawPolygon2DToShader(gv, 2);

				SetUsePixelShader(-1);
				SetUseTextureToShader(0, -1);
			}

			SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
			SetUseZBuffer3D(TRUE);
			SetWriteZBuffer3D(TRUE);
		}
	}
	else if (moonPSHandle_ == -1)
	{
		DrawString(20, 60, "MoonPS.cso 読み込み失敗", GetColor(255, 80, 80));
	}

	// Effekseerエフェクトの描画
	Effekseer_Sync3DSetting();
	DrawEffekseer3D();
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
	nextIgniteIndex_ = 0;
	igniteTimer_ = 0.0f;
	isIgniting_ = true;
}

void Stage::MakeMainStage(void)
{
	Transform planetTrans;
	planetTrans.SetModel(
		resMng_.LoadModelDuplicate(ResourceManager::SRC::BOSS_STAGE));
	planetTrans.scl = { 1.0f, 1.0f, 1.0f };
	planetTrans.quaRot = Quaternion();
	planetTrans.pos = { 0.0f, 0.0f, 0.0f };

	planetTrans.Update();

	// 半透明判定による貫通・Z書き込みスキップを防止
	MV1SetMaterialDrawBlendModeAll(planetTrans.modelId, DX_BLENDMODE_NOBLEND);
	MV1SetMaterialDrawAlphaTestAll(planetTrans.modelId, TRUE, DX_CMP_GREATER, 128);

	// モデルの自己発光(Emissive)と環境光反射(Ambient)をゼロにして、ライトなしでは真っ暗にする
	int matNum = MV1GetMaterialNum(planetTrans.modelId);
	for (int i = 0; i < matNum; ++i)
	{
		MV1SetMaterialEmiColor(planetTrans.modelId, i, GetColorF(0.0f, 0.0f, 0.0f, 1.0f));
		MV1SetMaterialAmbColor(planetTrans.modelId, i, GetColorF(0.0f, 0.0f, 0.0f, 1.0f));
	}

	planetTrans.MakeCollider(Collider::TYPE::STAGE);

	NAME name = NAME::MAIN_PLANET;
	std::shared_ptr<Planet> planet =
		std::make_shared<Planet>(
			name, Planet::TYPE::GROUND, planetTrans);
	planet->Init();
	planets_.emplace(name, std::move(planet));
}

void Stage::MakeEnvironment(void)
{
	auto skull = std::make_shared<Skull>();
	skull->Init();
	skull->SetPos({ -300.0f, -30.0f, 500.0f });
	skulls_.emplace_back(std::move(skull));

	skull = std::make_shared<Skull>();
	skull->Init();
	skull->SetPos({ 250.0f, -60.0f, 900.0f });
	skulls_.emplace_back(std::move(skull));

	skull = std::make_shared<Skull>();
	skull->Init();
	skull->SetPos({ -20.0f, -45.0f, 1600.0f });
	skulls_.emplace_back(std::move(skull));
}

void Stage::AddFlameWithLight(int effectRes, const FlameData& data, std::vector<int>& outHandles)
{
	if (effectRes != -1)
	{
		int handle = PlayEffekseer3DEffect(effectRes);
		SetPosPlayingEffekseer3DEffect(handle, data.pos.x, data.pos.y, data.pos.z);
		SetScalePlayingEffekseer3DEffect(handle, data.scale, data.scale, data.scale);

		int r = static_cast<int>(std::clamp(data.color.r, 0.0f, 1.0f) * 255.0f);
		int g = static_cast<int>(std::clamp(data.color.g, 0.0f, 1.0f) * 255.0f);
		int b = static_cast<int>(std::clamp(data.color.b, 0.0f, 1.0f) * 255.0f);
		int a = static_cast<int>(std::clamp(data.color.a, 0.0f, 1.0f) * 255.0f);
		SetColorPlayingEffekseer3DEffect(handle, r, g, b, a);

		outHandles.push_back(handle);
	}

	if (lightManager_ != nullptr)
	{
		COLOR_F lightColor = GetColorF(
			data.color.r * data.intensity,
			data.color.g * data.intensity,
			data.color.b * data.intensity,
			data.color.a
		);
		lightManager_->AddPointLight(data.pos, data.lightRange, lightColor);
	}
}

void Stage::DrawBossWater(void)
{
	if (waterVSHandle_ == -1 || waterPSHandle_ == -1 ||
		waterVSConstBufHandle_ == -1 || waterPSConstBufHandle_ == -1)
	{
		DrawString(20, 80, "WaterVS.cso / WaterPS.cso 読み込み失敗", GetColor(255, 80, 80));
		return;
	}

	const float currentWaterY = 50.0f;
	const VECTOR bossCenter = { 0.0f, currentWaterY, 115000.0f };
	const float halfSize = 40000.0f;

	const float minX = bossCenter.x - halfSize;
	const float maxX = bossCenter.x + halfSize;
	const float minZ = bossCenter.z - halfSize;
	const float maxZ = bossCenter.z + halfSize;

	VECTOR camPos = GetCameraPosition();

	// VS用定数バッファ更新
	MATRIX* pMat = static_cast<MATRIX*>(GetBufferShaderConstantBuffer(waterVSConstBufHandle_));
	if (pMat != nullptr)
	{
		MATRIX viewProj = MMult(GetCameraViewMatrix(), GetCameraProjectionMatrix());
		*pMat = MTranspose(viewProj);
		UpdateShaderConstantBuffer(waterVSConstBufHandle_);
		SetShaderConstantBuffer(waterVSConstBufHandle_, DX_SHADERTYPE_VERTEX, 4);
	}

	// PS用定数バッファ更新
	FLOAT4* pWater = static_cast<FLOAT4*>(GetBufferShaderConstantBuffer(waterPSConstBufHandle_));
	if (pWater != nullptr)
	{
		pWater[0] = FLOAT4{ minX, maxX, minZ, maxZ };
		pWater[1] = FLOAT4{ currentWaterY, step_, camPos.x, camPos.z };
		// 波の傾き 1.1f、基本透明度 0.62f（水中の石壁・柱の根元が透けて境界のパキッと感を消す）
		pWater[2] = FLOAT4{ camPos.y, 1.1f, 0.62f, 20000.0f };

		UpdateShaderConstantBuffer(waterPSConstBufHandle_);
		SetShaderConstantBuffer(waterPSConstBufHandle_, DX_SHADERTYPE_PIXEL, 6);
	}

	VERTEX3DSHADER v[6] = {};
	COLOR_U8 white = GetColorU8(255, 255, 255, 255);
	COLOR_U8 zero = GetColorU8(0, 0, 0, 0);
	VECTOR upNorm = VGet(0.0f, 1.0f, 0.0f);

	for (int i = 0; i < 6; ++i)
	{
		v[i].norm = upNorm;
		v[i].dif = white;
		v[i].spc = zero;
	}

	v[0].pos = VGet(minX, currentWaterY, maxZ); v[0].u = 0.0f; v[0].v = 1.0f;
	v[1].pos = VGet(maxX, currentWaterY, maxZ); v[1].u = 1.0f; v[1].v = 1.0f;
	v[2].pos = VGet(minX, currentWaterY, minZ); v[2].u = 0.0f; v[2].v = 0.0f;

	v[3].pos = VGet(maxX, currentWaterY, maxZ); v[3].u = 1.0f; v[3].v = 1.0f;
	v[4].pos = VGet(maxX, currentWaterY, minZ); v[4].u = 1.0f; v[4].v = 0.0f;
	v[5].pos = VGet(minX, currentWaterY, minZ); v[5].u = 0.0f; v[5].v = 0.0f;

	SetUseZBuffer3D(TRUE);
	SetWriteZBuffer3D(FALSE);
	SetUseBackCulling(FALSE);
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);

	lightManager_->SetReservePS(5);

	SetUseTextureToShader(0, -1);
	SetUseVertexShader(waterVSHandle_);
	SetUsePixelShader(waterPSHandle_);

	DrawPolygon3DToShader(v, 2);

	SetUseVertexShader(-1);
	SetUsePixelShader(-1);
	SetUseBackCulling(TRUE);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetWriteZBuffer3D(TRUE);
}