#include "StageFlameComponent.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <DxLib.h>
#include <EffekseerForDXLib.h>

#include "Manager/LightManager.h"
#include "Manager/SceneManager.h"
#include "Object/Stage/Moon.h"

StageFlameComponent::StageFlameComponent(void)
	:
	roadLightParams_{ 0.0f, 0.0f, 1.0f, ROAD_FLAME_LIGHT_RANGE, 0.0f, 0.0f, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f, 1.0f } },
	nextIgniteIndex_(0),
	igniteTimer_(0.0f),
	isIgniting_(false)
{
}

StageFlameComponent::~StageFlameComponent(void)
{
	StopAllHandles(roadFlameHandles_);
	StopAllHandles(bossFlameHandles_);
}

void StageFlameComponent::Init(int mainModelHandle, LightManager& lightManager, const Moon& moon, bool isInBossArea, bool isDissolveComplete)
{
	// 炎エフェクトリソースを1つだけ読み込み、道中・ボス部屋で色を変えて共有する
	flameEffectRes_ = LoadEffekseerEffect("Data/Effect/BlueFlame/BlueFlame.efkefc", FLAME_EFFECT_BASE_SCALE);

	// 通路周期ライト用定数バッファ作成 (PS: b8)
	roadLightConstBufHandle_ = CreateShaderConstantBuffer(sizeof(FLOAT4) * ROAD_LIGHT_FLOAT4_COUNT);

	CollectRoadFlames(mainModelHandle);
	SetupBossFlames();

	nextIgniteIndex_ = 0;
	igniteTimer_ = 0.0f;
	isIgniting_ = false;

	RefreshEnvironment(lightManager, moon, isInBossArea, isDissolveComplete);
}

void StageFlameComponent::Update(LightManager& lightManager)
{
	// ボス部屋の炎を着火（1+6 -> 2+7 -> 3+8 -> 4+9 -> 5）
	if (isIgniting_ && !bossRedFlames_.empty())
	{
		size_t total = bossRedFlames_.size();
		size_t half = total / PAIR_DIVISOR;
		size_t maxStep = (total + 1) / PAIR_DIVISOR;

		if (nextIgniteIndex_ < maxStep)
		{
			float dt = SceneManager::GetInstance().GetDeltaTime();
			igniteTimer_ += dt;

			if (igniteTimer_ >= IGNITE_INTERVAL_SEC)
			{
				igniteTimer_ -= IGNITE_INTERVAL_SEC;

				if (nextIgniteIndex_ < half)
				{
					// 左側 と 右側 をペアで同時に着火
					size_t leftIdx = nextIgniteIndex_;
					size_t rightIdx = nextIgniteIndex_ + half + (total % PAIR_DIVISOR);

					AddFlameWithLight(lightManager, bossRedFlames_[leftIdx], bossFlameHandles_);
					if (rightIdx < total)
					{
						AddFlameWithLight(lightManager, bossRedFlames_[rightIdx], bossFlameHandles_);
					}
				}
				else
				{
					// 最後に残った中央（5番目）を着火
					AddFlameWithLight(lightManager, bossRedFlames_[half], bossFlameHandles_);
				}

				lightManager.UpdateBuffer();

				nextIgniteIndex_++;
				if (nextIgniteIndex_ >= maxStep)
				{
					isIgniting_ = false;
				}
			}
		}
		else
		{
			isIgniting_ = false;
		}
	}
}

void StageFlameComponent::RefreshEnvironment(LightManager& lightManager, const Moon& moon, bool isInBossArea, bool isDissolveComplete)
{
	lightManager.Clear();

	// 月光と照り返しは共通で登録
	moon.RegisterLights(lightManager);

	if (isInBossArea)
	{
		// ボス部屋にいる時：道中の青い炎と通路周期ライトをすべて停止
		StopAllHandles(roadFlameHandles_);
		UpdateRoadLightBuffer(false);

		// ディゾルブ完了時のみボス部屋の赤い炎とライトを有効化
		// ※順次着火演出中（isIgniting_）は Update() 側で点灯させる
		if (isDissolveComplete && !isIgniting_)
		{
			if (bossFlameHandles_.empty())
			{
				for (const auto& flame : bossRedFlames_)
				{
					AddFlameWithLight(lightManager, flame, bossFlameHandles_);
				}
			}
			else
			{
				for (const auto& flame : bossRedFlames_)
				{
					COLOR_F lightColor = GetColorF(
						flame.color.r * flame.intensity,
						flame.color.g * flame.intensity,
						flame.color.b * flame.intensity,
						flame.color.a
					);
					lightManager.AddPointLight(flame.pos, flame.lightRange, lightColor);
				}
			}
		}
		else if (!isDissolveComplete)
		{
			StopAllHandles(bossFlameHandles_);
		}
	}
	else
	{
		// 道中にいる時：ボス部屋の赤い炎をすべて停止
		StopAllHandles(bossFlameHandles_);

		// 道中の青い炎エフェクトを再生（ライトは LightManager ではなく b8 の周期シェーダーで高速処理）
		if (roadFlameHandles_.empty())
		{
			for (const auto& flame : roadBlueFlames_)
			{
				PlayFlameEffectOnly(flame, roadFlameHandles_);
			}
		}
		UpdateRoadLightBuffer(true);
	}

	lightManager.UpdateBuffer();
}

void StageFlameComponent::StartBossFlameIgnition(void)
{
	StopAllHandles(bossFlameHandles_);
	nextIgniteIndex_ = 0;
	igniteTimer_ = 0.0f;
	isIgniting_ = true;
}

void StageFlameComponent::CollectRoadFlames(int mainModelHandle)
{
	roadBlueFlames_.clear();
	if (mainModelHandle == -1) return;

	float minZ = 1.0e9f;
	float maxZ = -1.0e9f;
	float sumAbsX = 0.0f;
	float sumY = 0.0f;
	std::vector<float> uniqueZs;

	for (int i = 0; i <= ROAD_TORCH_MAX_INDEX; ++i)
	{
		char frameName[FRAME_NAME_BUF_SIZE];
		if (i == 0)
		{
			sprintf_s(frameName, "Wall_Torch");
		}
		else
		{
			sprintf_s(frameName, "Wall_Torch.%03d", i);
		}

		int frameIndex = MV1SearchFrame(mainModelHandle, frameName);
		if (frameIndex != -1)
		{
			VECTOR torchPos = MV1GetFramePosition(mainModelHandle, frameIndex);
			if (torchPos.x > 0.0f)
			{
				torchPos.x -= ROAD_TORCH_OFFSET_X;
			}
			else
			{
				torchPos.x += ROAD_TORCH_OFFSET_X;
			}
			torchPos.y += ROAD_TORCH_OFFSET_Y;

			FlameData blueTorch = {
				torchPos,
				ROAD_FLAME_SCALE,
				ROAD_FLAME_COLOR,
				ROAD_FLAME_INTENSITY,
				ROAD_FLAME_LIGHT_RANGE
			};
			roadBlueFlames_.push_back(blueTorch);

			minZ = (std::min)(minZ, torchPos.z);
			maxZ = (std::max)(maxZ, torchPos.z);
			sumAbsX += std::fabs(torchPos.x);
			sumY += torchPos.y;
			uniqueZs.push_back(torchPos.z);
		}
	}

	// 収集した松明の座標から、周期シェーダー用のパラメータ（始点Z・終点Z・間隔Z・X・Y）を自動算出
	if (!roadBlueFlames_.empty())
	{
		float count = static_cast<float>(roadBlueFlames_.size());
		roadLightParams_.startZ = minZ;
		roadLightParams_.endZ = maxZ;
		roadLightParams_.absX = sumAbsX / count;
		roadLightParams_.posY = sumY / count;
		roadLightParams_.range = ROAD_FLAME_LIGHT_RANGE;
		roadLightParams_.color = GetColorF(
			ROAD_FLAME_COLOR.r * ROAD_FLAME_INTENSITY,
			ROAD_FLAME_COLOR.g * ROAD_FLAME_INTENSITY,
			ROAD_FLAME_COLOR.b * ROAD_FLAME_INTENSITY,
			ROAD_FLAME_COLOR.a
		);

		// Z座標をソートして隣接する松明のZ間隔を計算する（左右ペアの同Z重複を除外）
		std::sort(uniqueZs.begin(), uniqueZs.end());
		uniqueZs.erase(
			std::unique(uniqueZs.begin(), uniqueZs.end(), [](float a, float b) { return std::fabs(a - b) < 10.0f; }),
			uniqueZs.end()
		);

		if (uniqueZs.size() >= 2)
		{
			roadLightParams_.stepZ = (uniqueZs.back() - uniqueZs.front()) / static_cast<float>(uniqueZs.size() - 1);
		}
		else
		{
			roadLightParams_.stepZ = 3000.0f;
		}
	}
}

void StageFlameComponent::UpdateRoadLightBuffer(bool isRoadActive) const
{
	if (!roadLightConstBufHandle_.IsValid())
	{
		return;
	}

	float activeFlag = (isRoadActive && !roadBlueFlames_.empty()) ? 1.0f : 0.0f;

	FLOAT4* pBuf = static_cast<FLOAT4*>(GetBufferShaderConstantBuffer(roadLightConstBufHandle_));
	if (pBuf != nullptr)
	{
		pBuf[0] = FLOAT4{
			roadLightParams_.startZ,
			roadLightParams_.endZ,
			roadLightParams_.stepZ,
			roadLightParams_.range
		};
		pBuf[1] = FLOAT4{
			roadLightParams_.absX,
			roadLightParams_.posY,
			activeFlag,
			0.0f
		};
		pBuf[2] = FLOAT4{
			roadLightParams_.color.r,
			roadLightParams_.color.g,
			roadLightParams_.color.b,
			roadLightParams_.color.a
		};

		UpdateShaderConstantBuffer(roadLightConstBufHandle_);
		SetShaderConstantBuffer(roadLightConstBufHandle_, DX_SHADERTYPE_PIXEL, ROAD_LIGHT_CONST_BUF_SLOT);
	}
}

void StageFlameComponent::SetupBossFlames(void)
{
	bossRedFlames_ = {
		{ { -15575.0f, 4210.0f, 100600.0f }, BOSS_FLAME_SCALE, BOSS_FLAME_COLOR, BOSS_FLAME_INTENSITY, BOSS_FLAME_LIGHT_RANGE }, // 1番目
		{ { -21380.0f, 4210.0f, 110500.0f }, BOSS_FLAME_SCALE, BOSS_FLAME_COLOR, BOSS_FLAME_INTENSITY, BOSS_FLAME_LIGHT_RANGE }, // 2番目
		{ { -21320.0f, 4210.0f, 123900.0f }, BOSS_FLAME_SCALE, BOSS_FLAME_COLOR, BOSS_FLAME_INTENSITY, BOSS_FLAME_LIGHT_RANGE }, // 3番目
		{ { -15570.0f, 4210.0f, 132550.0f }, BOSS_FLAME_SCALE, BOSS_FLAME_COLOR, BOSS_FLAME_INTENSITY, BOSS_FLAME_LIGHT_RANGE }, // 4番目
		{ { -200.0f,   4210.0f, 137400.0f }, BOSS_FLAME_SCALE, BOSS_FLAME_COLOR, BOSS_FLAME_INTENSITY, BOSS_FLAME_LIGHT_RANGE }, // 5番目
		{ { 15275.0f,  4210.0f, 100600.0f }, BOSS_FLAME_SCALE, BOSS_FLAME_COLOR, BOSS_FLAME_INTENSITY, BOSS_FLAME_LIGHT_RANGE }, // 6番目
		{ { 21000.0f,  4210.0f, 110500.0f }, BOSS_FLAME_SCALE, BOSS_FLAME_COLOR, BOSS_FLAME_INTENSITY, BOSS_FLAME_LIGHT_RANGE }, // 7番目
		{ { 21020.0f,  4210.0f, 123900.0f }, BOSS_FLAME_SCALE, BOSS_FLAME_COLOR, BOSS_FLAME_INTENSITY, BOSS_FLAME_LIGHT_RANGE }, // 8番目
		{ { 15270.0f,  4210.0f, 132550.0f }, BOSS_FLAME_SCALE, BOSS_FLAME_COLOR, BOSS_FLAME_INTENSITY, BOSS_FLAME_LIGHT_RANGE }, // 9番目
	};
}

void StageFlameComponent::PlayFlameEffectOnly(const FlameData& data, std::vector<int>& outHandles)
{
	if (flameEffectRes_.IsValid())
	{
		int handle = PlayEffekseer3DEffect(flameEffectRes_);
		SetPosPlayingEffekseer3DEffect(handle, data.pos.x, data.pos.y, data.pos.z);
		SetScalePlayingEffekseer3DEffect(handle, data.scale, data.scale, data.scale);

		int r = static_cast<int>(std::clamp(data.color.r, 0.0f, 1.0f) * COLOR_BYTE_MAX);
		int g = static_cast<int>(std::clamp(data.color.g, 0.0f, 1.0f) * COLOR_BYTE_MAX);
		int b = static_cast<int>(std::clamp(data.color.b, 0.0f, 1.0f) * COLOR_BYTE_MAX);
		int a = static_cast<int>(std::clamp(data.color.a, 0.0f, 1.0f) * COLOR_BYTE_MAX);
		SetColorPlayingEffekseer3DEffect(handle, r, g, b, a);

		outHandles.push_back(handle);
	}
}

void StageFlameComponent::AddFlameWithLight(LightManager& lightManager, const FlameData& data, std::vector<int>& outHandles)
{
	PlayFlameEffectOnly(data, outHandles);

	COLOR_F lightColor = GetColorF(
		data.color.r * data.intensity,
		data.color.g * data.intensity,
		data.color.b * data.intensity,
		data.color.a
	);
	lightManager.AddPointLight(data.pos, data.lightRange, lightColor);
}

void StageFlameComponent::StopAllHandles(std::vector<int>& handles)
{
	for (int handle : handles)
	{
		StopEffekseer3DEffect(handle);
	}
	handles.clear();
}