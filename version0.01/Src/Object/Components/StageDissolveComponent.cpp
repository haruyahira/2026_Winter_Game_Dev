#include "StageDissolveComponent.h"

#include <algorithm>
#include <functional>

#include <DxLib.h>

#include "Manager/SceneManager.h"
#include "Object/Stage/Planet.h"

StageDissolveComponent::StageDissolveComponent(void)
	:
	doorMin_{ 0.0f, 0.0f, 0.0f },
	doorMax_{ 0.0f, 0.0f, 0.0f },
	doorMaxZ_(DEFAULT_DOOR_MAX_Z),
	dissolveThresholdY_(DISSOLVE_START_VALUE),
	isDissolving_(false),
	mesh0MinY_(DEFAULT_MESH0_MIN_Y),
	mesh0MaxY_(DEFAULT_MESH0_MAX_Y)
{
}

StageDissolveComponent::~StageDissolveComponent(void)
{
}

void StageDissolveComponent::Init(int mainModelHandle, int doorFrameIdx, int mesh0FrameIdx)
{
	// 扉ポータル用定数バッファ作成
	doorConstBufHandle_ = CreateShaderConstantBuffer(sizeof(FLOAT4) * CONST_BUF_FLOAT4_COUNT);

	// ディゾルブ用定数バッファ作成
	dissolveConstBufHandle_ = CreateShaderConstantBuffer(sizeof(FLOAT4) * CONST_BUF_FLOAT4_COUNT);

	dissolveThresholdY_ = DISSOLVE_START_VALUE;
	isDissolving_ = false;

	if (mainModelHandle == -1) return;

	// Door の3D開口部AABBを取得
	if (doorFrameIdx != -1)
	{
		VECTOR foundMin = VGet(BOUNDS_INIT_LIMIT, BOUNDS_INIT_LIMIT, BOUNDS_INIT_LIMIT);
		VECTOR foundMax = VGet(-BOUNDS_INIT_LIMIT, -BOUNDS_INIT_LIMIT, -BOUNDS_INIT_LIMIT);
		bool hasMesh = false;

		CalcFrameBounds(mainModelHandle, doorFrameIdx, foundMin, foundMax, hasMesh);
		if (hasMesh)
		{
			doorMin_ = foundMin;
			doorMax_ = foundMax;
			doorMaxZ_ = foundMax.z;
		}
	}

	// Mesh_0 のワールドY座標範囲を取得
	if (mesh0FrameIdx != -1)
	{
		VECTOR foundMin = VGet(BOUNDS_INIT_LIMIT, BOUNDS_INIT_LIMIT, BOUNDS_INIT_LIMIT);
		VECTOR foundMax = VGet(-BOUNDS_INIT_LIMIT, -BOUNDS_INIT_LIMIT, -BOUNDS_INIT_LIMIT);
		bool hasMesh0 = false;

		CalcFrameBounds(mainModelHandle, mesh0FrameIdx, foundMin, foundMax, hasMesh0);
		if (hasMesh0)
		{
			mesh0MinY_ = foundMin.y;
			mesh0MaxY_ = foundMax.y;
		}
	}
}

void StageDissolveComponent::StartDissolve(void)
{
	if (!IsComplete())
	{
		isDissolving_ = true;
	}
}

bool StageDissolveComponent::Update(void)
{
	bool wasComplete = IsComplete();
	float dt = SceneManager::GetInstance().GetDeltaTime();

	if (isDissolving_)
	{
		float currentSpeed = (dissolveThresholdY_ < DISSOLVE_PHASE1_END)
			? DISSOLVE_PHASE1_SPEED_PER_SEC
			: DISSOLVE_PHASE2_SPEED_PER_SEC;
		dissolveThresholdY_ += currentSpeed * dt;

		if (dissolveThresholdY_ >= DISSOLVE_COMPLETE_VALUE)
		{
			dissolveThresholdY_ = DISSOLVE_COMPLETE_VALUE;
			isDissolving_ = false;
		}
	}

	dissolveThresholdY_ = std::clamp(dissolveThresholdY_, DISSOLVE_START_VALUE, DISSOLVE_COMPLETE_VALUE);

	return (wasComplete != IsComplete());
}

void StageDissolveComponent::BindNormalPass(float doorOpenRatio, float step) const
{
	// 扉ポータル用定数バッファを更新してバインド
	if (doorConstBufHandle_.IsValid())
	{
		FLOAT4* pBuf = static_cast<FLOAT4*>(GetBufferShaderConstantBuffer(doorConstBufHandle_));
		if (pBuf != nullptr)
		{
			pBuf[0] = FLOAT4{ doorMin_.x, doorMin_.y, doorMin_.z, doorOpenRatio };
			pBuf[1] = FLOAT4{ doorMax_.x, doorMax_.y, DOOR_PORTAL_PARAM_Z, 0.0f };
			UpdateShaderConstantBuffer(doorConstBufHandle_);
			SetShaderConstantBuffer(doorConstBufHandle_, DX_SHADERTYPE_PIXEL, DOOR_CONST_BUF_SLOT);
		}
	}

	// 通常ステージ描画時はディゾルブ無効にしてバインド
	if (dissolveConstBufHandle_.IsValid())
	{
		const float startY = mesh0MinY_ + DISSOLVE_START_OFFSET_Y;
		const float endY = mesh0MaxY_ + DISSOLVE_END_OFFSET_Y;
		float holoProgress = std::clamp(dissolveThresholdY_ / DISSOLVE_PHASE1_END, 0.0f, 1.0f);
		float solidProgress = std::clamp((dissolveThresholdY_ - SOLID_PROGRESS_DELAY) / SOLID_PROGRESS_RANGE, 0.0f, 1.0f);

		FLOAT4* pDissolve = static_cast<FLOAT4*>(GetBufferShaderConstantBuffer(dissolveConstBufHandle_));
		if (pDissolve != nullptr)
		{
			pDissolve[0] = FLOAT4{ startY + (endY - startY) * holoProgress, startY + (endY - startY) * solidProgress, DISSOLVE_MODE_OFF, step };
			pDissolve[1] = DISSOLVE_SHADER_PARAMS;
			UpdateShaderConstantBuffer(dissolveConstBufHandle_);
			SetShaderConstantBuffer(dissolveConstBufHandle_, DX_SHADERTYPE_PIXEL, DISSOLVE_CONST_BUF_SLOT);
		}
	}
}

void StageDissolveComponent::DrawDissolveMesh(Planet& mainPlanet, int mainModelHandle, int mesh0FrameIdx, float step) const
{
	if (mainModelHandle == -1 || mesh0FrameIdx == -1 || !dissolveConstBufHandle_.IsValid())
	{
		return;
	}

	const float startY = mesh0MinY_ + DISSOLVE_START_OFFSET_Y;
	const float endY = mesh0MaxY_ + DISSOLVE_END_OFFSET_Y;
	float holoProgress = std::clamp(dissolveThresholdY_ / DISSOLVE_PHASE1_END, 0.0f, 1.0f);
	float solidProgress = std::clamp((dissolveThresholdY_ - SOLID_PROGRESS_DELAY) / SOLID_PROGRESS_RANGE, 0.0f, 1.0f);

	FLOAT4* pDissolve = static_cast<FLOAT4*>(GetBufferShaderConstantBuffer(dissolveConstBufHandle_));
	if (pDissolve != nullptr)
	{
		pDissolve[0] = FLOAT4{ startY + (endY - startY) * holoProgress, startY + (endY - startY) * solidProgress, DISSOLVE_MODE_ON, step };
		pDissolve[1] = DISSOLVE_SHADER_PARAMS;
		UpdateShaderConstantBuffer(dissolveConstBufHandle_);
		SetShaderConstantBuffer(dissolveConstBufHandle_, DX_SHADERTYPE_PIXEL, DISSOLVE_CONST_BUF_SLOT);
	}

	// ディゾルブ演出中のみ裏面が透けないよう両面描画にする（完了後は遠距離Zファイティング防止のため通常カリング）
	bool isDissolving = !IsComplete();
	int meshNum = MV1GetMeshNum(mainModelHandle);
	std::vector<int> prevCullings(meshNum);
	if (isDissolving)
	{
		for (int i = 0; i < meshNum; ++i)
		{
			prevCullings[i] = MV1GetMeshBackCulling(mainModelHandle, i);
			MV1SetMeshBackCulling(mainModelHandle, i, DX_CULLING_NONE);
		}
	}

	MV1SetFrameVisible(mainModelHandle, mesh0FrameIdx, TRUE);
	mainPlanet.DrawFrame(mesh0FrameIdx);

	// カリング設定を元に戻す
	if (isDissolving)
	{
		for (int i = 0; i < meshNum; ++i)
		{
			MV1SetMeshBackCulling(mainModelHandle, i, prevCullings[i]);
		}
	}

	// 他に影響しないようディゾルブ無効に戻す
	if (pDissolve != nullptr)
	{
		pDissolve[0].z = DISSOLVE_MODE_OFF;
		UpdateShaderConstantBuffer(dissolveConstBufHandle_);
	}
}

void StageDissolveComponent::CalcFrameBounds(int modelHandle, int rootFrameIdx, VECTOR& outMin, VECTOR& outMax, bool& outHasMesh) const
{
	std::function<void(int)> traverse = [&](int frameIdx)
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
							outMin.x = (std::min)(outMin.x, w.x);
							outMin.y = (std::min)(outMin.y, w.y);
							outMin.z = (std::min)(outMin.z, w.z);
							outMax.x = (std::max)(outMax.x, w.x);
							outMax.y = (std::max)(outMax.y, w.y);
							outMax.z = (std::max)(outMax.z, w.z);
						}
					}
				}
				outHasMesh = true;
			}

			int childNum = MV1GetFrameChildNum(modelHandle, frameIdx);
			for (int c = 0; c < childNum; ++c)
			{
				traverse(MV1GetFrameChild(modelHandle, frameIdx, c));
			}
		};

	traverse(rootFrameIdx);
}