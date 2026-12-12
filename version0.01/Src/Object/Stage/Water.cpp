#include "Water.h"

#include <DxLib.h>

#include "Application.h"
#include "Manager/LightManager.h"

Water::Water(void)
	: waterY_(DEFAULT_WATER_Y)
	, isBeamActive_(false)
	, beamStartPos_{ 0.0f, 0.0f, 0.0f }
	, beamEndPos_{ 0.0f, 0.0f, 0.0f }
	, beamIntensity_(0.0f)
{
}

Water::~Water(void)
{
}

void Water::Init(void)
{
	waterVSHandle_ = LoadVertexShader((Application::PATH_SHADER + "WaterVS.cso").c_str());
	waterPSHandle_ = LoadPixelShader((Application::PATH_SHADER + "WaterPS.cso").c_str());

	// 水面用定数バッファ作成 (VS: b4 / PS: b6 ※FLOAT4×5に拡張)
	waterVSConstBufHandle_ = CreateShaderConstantBuffer(sizeof(MATRIX));
	waterPSConstBufHandle_ = CreateShaderConstantBuffer(sizeof(FLOAT4) * 5);
}

void Water::SetBeamReflection(bool isActive, const VECTOR& startPos, const VECTOR& endPos, float intensity)
{
	isBeamActive_ = isActive;
	beamStartPos_ = startPos;
	beamEndPos_ = endPos;
	beamIntensity_ = isActive ? intensity : 0.0f;
}

void Water::Draw(LightManager& lightManager, float step, bool canRender) const
{
	if (!waterVSHandle_.IsValid() || !waterPSHandle_.IsValid() ||
		!waterVSConstBufHandle_.IsValid() || !waterPSConstBufHandle_.IsValid())
	{
		DrawString(20, 80, "WaterVS.cso / WaterPS.cso 読み込み失敗", GetColor(255, 80, 80));
		return;
	}

	if (!canRender)
	{
		return;
	}

	VECTOR camPos = GetCameraPosition();

	const float minX = BOSS_CENTER.x - HALF_SIZE;
	const float maxX = BOSS_CENTER.x + HALF_SIZE;
	const float minZ = BOSS_CENTER.z - HALF_SIZE;
	const float maxZ = BOSS_CENTER.z + HALF_SIZE;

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
		pWater[1] = FLOAT4{ waterY_, step, camPos.x, camPos.z };
		pWater[2] = FLOAT4{ camPos.y, 1.1f, 0.62f, 20000.0f };
		pWater[3] = FLOAT4{ beamStartPos_.x, beamStartPos_.y, beamStartPos_.z, isBeamActive_ ? beamIntensity_ : 0.0f };
		pWater[4] = FLOAT4{ beamEndPos_.x, beamEndPos_.y, beamEndPos_.z, 12000.0f };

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

	v[0].pos = VGet(minX, waterY_, maxZ); v[0].u = 0.0f; v[0].v = 1.0f;
	v[1].pos = VGet(maxX, waterY_, maxZ); v[1].u = 1.0f; v[1].v = 1.0f;
	v[2].pos = VGet(minX, waterY_, minZ); v[2].u = 0.0f; v[2].v = 0.0f;

	v[3].pos = VGet(maxX, waterY_, maxZ); v[3].u = 1.0f; v[3].v = 1.0f;
	v[4].pos = VGet(maxX, waterY_, minZ); v[4].u = 1.0f; v[4].v = 0.0f;
	v[5].pos = VGet(minX, waterY_, minZ); v[5].u = 0.0f; v[5].v = 0.0f;

	SetUseZBuffer3D(TRUE);
	SetWriteZBuffer3D(FALSE);
	SetUseBackCulling(FALSE);
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);

	lightManager.SetReservePS(5);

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