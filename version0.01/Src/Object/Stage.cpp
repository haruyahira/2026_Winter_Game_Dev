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
	,moonWorldPos_ (DEFAULT_MOON_POS)
{
	activeName_ = NAME::MAIN_PLANET;
	step_ = 0.0f;

	lightManager_ = new LightManager();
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
	if (flameEffectRes_ != -1)
	{
		DeleteEffekseerEffect(flameEffectRes_);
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
}

void Stage::Init(void)
{
	MakeMainStage();
	step_ = -1.0f;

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

	flameEffectRes_ = LoadEffekseerEffect("Data/Effect/BlueFlame/BlueFlame.efkefc", 168.0f);

	// 月・光芒用ピクセルシェーダーの読み込み
	moonPSHandle_ = LoadPixelShader((Application::PATH_SHADER + "MoonPS.cso").c_str());
	godRayPSHandle_ = LoadPixelShader((Application::PATH_SHADER + "GodRayPS.cso").c_str());
	moonDummyTex_ = MakeGraph(1, 1);
	FillGraph(moonDummyTex_, 255, 255, 255);

	// 遮蔽マスク描画用スクリーン作成
	int screenW = 0, screenH = 0;
	GetDrawScreenSize(&screenW, &screenH);
	moonScreen_ = MakeScreen(screenW, screenH, FALSE);

	// 扉ポータル用定数バッファ作成 (b6スロット用)
	doorConstBufHandle_ = CreateShaderConstantBuffer(sizeof(FLOAT4) * 2);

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

			// Doorフレームとその子階層にある全メッシュのバウンディングボックスをワールド座標変換して統合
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
	}

	// ライトマネージャーの初期化
	lightManager_->Clear();

	// 合体モデル内の「ボス部屋の中心座標」
	VECTOR bossAreaPos = { 4000.0f, -490.0f, 72400.0f };

	// ボスステージ用のポイントライト（到達半径を広げて部屋全体を強く照らす）
	lightManager_->AddPointLight(
		moonWorldPos_,
		MOON_LIGHT_RANGE,
		MOON_LIGHT_COLOR
	);

	// 月光が地面・空気中で反射した照り返し（影の暗さを和らげる補助光）
	lightManager_->AddPointLight(
		{ bossAreaPos.x, bossAreaPos.y + MOON_BOUNCE_HEIGHT_OFFSET, bossAreaPos.z },
		MOON_BOUNCE_LIGHT_RANGE,
		MOON_BOUNCE_LIGHT_COLOR
	);

	// 道中ステージの松明エフェクト＆ポイントライト
	if (flameEffectRes_ != -1 && planets_.find(NAME::MAIN_PLANET) != planets_.end())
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

				int handle = PlayEffekseer3DEffect(flameEffectRes_);
				SetPosPlayingEffekseer3DEffect(handle, torchPos.x, torchPos.y, torchPos.z);
				flamePlayingHandles_.push_back(handle);

				lightManager_->AddPointLight(
					torchPos,
					4100.0f,
					GetColorF(0.0f, 0.8f, 2.0f, 1.0f)
				);
			}
		}
	}

	// 両方分のライトを一括でGPUに転送
	lightManager_->UpdateBuffer();
}

void Stage::Update(void)
{
	UpdateEffekseer3D();

	for (const auto& s : planets_)
	{
		s.second->Update();
	}
}

void Stage::Draw(void)
{
	// =========================================================
	// 1. 3Dステージの描画
	// =========================================================
	lightManager_->SetReservePS(5);

	// 扉の開閉（存在）状態を判定（0.0f = 扉あり・遮断 / 1.0f = 扉なし・開口部から光が漏れる）
	float doorOpenRatio = 1.0f;
	if (doorFrameIdx_ != -1 && planets_.find(NAME::MAIN_PLANET) != planets_.end())
	{
		int modelHandle = planets_[NAME::MAIN_PLANET]->GetTransform().modelId;
		bool isVisible = (MV1GetFrameVisible(modelHandle, doorFrameIdx_) == TRUE);
		doorOpenRatio = isVisible ? 0.0f : 1.0f;
	}

	// 扉ポータル用定数バッファを更新してスロット b6 にバインド（Planet::Drawのb4と競合しない）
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

	SetUseZBuffer3D(TRUE);
	SetWriteZBuffer3D(TRUE);

	for (const auto& s : planets_)
	{
		s.second->Draw();
	}

	SetUseVertexShader(-1);
	SetUsePixelShader(-1);

	// =========================================================
	// 2. 満月と光芒（ゴッドレイ）の描画（ボス部屋内限定・DoorとMesh_0で遮蔽）
	// =========================================================
	VECTOR camPos = GetCameraPosition();

	// 扉が存在するときはボス部屋に入るまで月を描画せず、扉がないときは開口部越しに渡り廊下からも見える
	bool canSeeMoon = (doorOpenRatio > 0.01f) || (camPos.z > doorMaxZ_ + 50.0f);

	if (moonPSHandle_ != -1 && moonScreen_ != -1 && canSeeMoon)
	{
		// 扉が閉まっている場合はドア通過後からフェードイン、開いている場合はそのまま表示
		float roomFade = (doorOpenRatio > 0.01f)
			? 1.0f
			: std::clamp((camPos.z - (doorMaxZ_ + 50.0f)) / 1200.0f, 0.0f, 1.0f);

		// ボス部屋上空の月位置（コンストラクタの moonWorldPos_ を使用）
		VECTOR subVec = VSub(moonWorldPos_, camPos);
		float actualDist = VSize(subVec);
		VECTOR dirToMoon = VNorm(subVec);
		VECTOR moonPos = VAdd(camPos, VScale(dirToMoon, 15000.0f));

		// カメラ距離と画角からスクリーン上の見かけの半径を算出
		int screenW = 0, screenH = 0;
		GetDrawScreenSize(&screenW, &screenH);
		float fov = GetCameraFov();
		float safeDist = (actualDist > 1000.0f) ? actualDist : 1000.0f;

		// ワールド空間でのポリゴン半径
		float worldRadius = 9000.0f;
		float drawRadius = (worldRadius / (safeDist * tanf(fov * 0.5f))) * (screenH * 0.5f);

		VECTOR screenPos = ConvWorldPosToScreenPos(moonPos);

		if (screenPos.z > 0.0f && screenPos.z < 1.0f)
		{
			int prevScreen = GetDrawScreen();
			VECTOR camTarget = GetCameraTarget();
			float camNear = GetCameraNear();
			float camFar = GetCameraFar();

			// -----------------------------------------------------
			// Step A: moonScreen_ を完全な黒で塗りつぶしてから月を描画
			// -----------------------------------------------------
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

			// 黄色よりの白色 (R:1.0, G:0.90, B:0.65) / 明るさ (1.45 * roomFade)
			SetPSConstF(0, FLOAT4{ 1.0f, 0.90f, 0.65f, 1.45f * roomFade });

			DrawPolygon2DToShader(v, 2);
			SetUsePixelShader(-1);

			// -----------------------------------------------------
			// Step B: "Door" と "Mesh_0"（鳥居等）を真っ黒(RGB=0)で上書きして遮蔽
			// -----------------------------------------------------
			if (planets_.find(NAME::MAIN_PLANET) != planets_.end())
			{
				int modelHandle = planets_[NAME::MAIN_PLANET]->GetTransform().modelId;

				SetCameraNearFar(camNear, camFar);
				SetCameraPositionAndTarget_UpVecY(camPos, camTarget);
				SetupCamera_Perspective(fov);

				SetUseZBuffer3D(TRUE);
				SetWriteZBuffer3D(TRUE);
				SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

				// オリジナルシェーダーを無効化し、ライティング有効＋全ライトOFF＋環境光0で確実に真っ黒にする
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

			// -----------------------------------------------------
			// Step C: 元の画面に戻し、月本体＋光芒（ゴッドレイ）を加算合成
			// -----------------------------------------------------
			SetDrawScreen(prevScreen);
			SetCameraNearFar(camNear, camFar);
			SetCameraPositionAndTarget_UpVecY(camPos, camTarget);
			SetupCamera_Perspective(fov);

			SetUseZBuffer3D(FALSE);
			SetWriteZBuffer3D(FALSE);
			SetDrawBlendMode(DX_BLENDMODE_ADD, 255);

			// 1) 遮蔽物で切り抜かれた月本体を描画
			DrawGraph(0, 0, moonScreen_, FALSE);

			// 2) 月から空間へ差し込む光の筋（ゴッドレイ）を描画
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

				// b4 レジスタ: [0]=月のUV, 密度(0.96), 重み(0.085) / [1]=減衰(0.965), 露出(1.10 * roomFade), 最大UV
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

	// =========================================================
	// 3. Effekseerエフェクトの描画（松明の炎など）
	// =========================================================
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