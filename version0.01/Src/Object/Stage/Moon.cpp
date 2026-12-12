#include "Moon.h"

#include <algorithm>
#include <cmath>

#include <DxLib.h>

#include "Application.h"
#include "Manager/LightManager.h"

Moon::Moon(void)
	: moonWorldPos_(DEFAULT_MOON_POS)
{
}

Moon::~Moon(void)
{
}

void Moon::Init(void)
{
	intensity_ = 1.0f;

	// 月・光芒用ピクセルシェーダーの読み込み
	moonPSHandle_ = LoadPixelShader((Application::PATH_SHADER + "MoonPS.cso").c_str());
	godRayPSHandle_ = LoadPixelShader((Application::PATH_SHADER + "GodRayPS.cso").c_str());

	// Direct3D 11 用定数バッファ作成 (PS: b4)
	moonPSConstBufHandle_ = CreateShaderConstantBuffer(sizeof(FLOAT4));
	godRayPSConstBufHandle_ = CreateShaderConstantBuffer(sizeof(FLOAT4) * 2);

	moonDummyTex_ = MakeGraph(1, 1);
	FillGraph(moonDummyTex_, 255, 255, 255);

	// 遮蔽マスク描画用スクリーン作成
	int screenW = 0, screenH = 0;
	GetDrawScreenSize(&screenW, &screenH);
	moonScreen_ = MakeScreen(screenW, screenH, FALSE);
}

void Moon::RegisterLights(LightManager& lightManager) const
{
	// ボス部屋の中心（Z=115000.0f 付近）に月光の照り返しを降らせる
	VECTOR bossAreaCenter = { 0.0f, 1500.0f, 115000.0f };

	float t = std::clamp(intensity_, 0.0f, 1.0f);
	float lightScale = MOON_WEAK_LIGHT_SCALE + (1.0f - MOON_WEAK_LIGHT_SCALE) * t;

	// 月からの主光源
	COLOR_F scaledMoonColor = {
		MOON_LIGHT_COLOR.r * lightScale,
		MOON_LIGHT_COLOR.g * lightScale,
		MOON_LIGHT_COLOR.b * lightScale,
		MOON_LIGHT_COLOR.a
	};
	lightManager.AddPointLight(moonWorldPos_, MOON_LIGHT_RANGE, scaledMoonColor);

	// ボス部屋の床や水面を照らす月光の照り返し（控えめな青白色）
	COLOR_F scaledBounceColor = {
		0.12f * lightScale,
		0.18f * lightScale,
		0.30f * lightScale,
		1.0f
	};
	lightManager.AddPointLight(
		bossAreaCenter,
		80000.0f,
		scaledBounceColor
	);
}

void Moon::Draw(int mainModelHandle, int doorFrameIdx, int mesh0FrameIdx, float doorOpenRatio, float doorMaxZ) const
{
	VECTOR camPos = GetCameraPosition();
	bool canSeeMoon = (doorOpenRatio > 0.01f) || (camPos.z > doorMaxZ + 50.0f);

	if (moonPSHandle_.IsValid() && moonScreen_.IsValid() && canSeeMoon)
	{
		float roomFade = (doorOpenRatio > 0.01f)
			? 1.0f
			: std::clamp((camPos.z - (doorMaxZ + 50.0f)) / 1200.0f, 0.0f, 1.0f);

		// 0.0f（薄い色） ～ 1.0f（本来の色）の補間係数
		float t = std::clamp(intensity_, 0.0f, 1.0f);

		VECTOR subVec = VSub(moonWorldPos_, camPos);
		float actualDist = VSize(subVec);
		VECTOR dirToMoon = VNorm(subVec);
		VECTOR moonPos = VAdd(camPos, VScale(dirToMoon, 15000.0f));

		int screenW = 0, screenH = 0;
		GetDrawScreenSize(&screenW, &screenH);
		float fov = GetCameraFov();
		float safeDist = (actualDist > 1000.0f) ? actualDist : 1000.0f;

		float worldRadius = 5000.0f;
		float drawRadius = (worldRadius / (safeDist * tanf(fov * 0.5f))) * (screenH * 0.5f);

		VECTOR screenPos = ConvWorldPosToScreenPos(moonPos);

		const float margin = drawRadius + screenW * 0.35f;
		bool isOnScreen = (screenPos.z > 0.0f && screenPos.z < 1.0f) &&
			(screenPos.x >= -margin && screenPos.x <= screenW + margin) &&
			(screenPos.y >= -margin && screenPos.y <= screenH + margin);

		if (isOnScreen)
		{
			int prevScreen = GetDrawScreen();
			VECTOR camTarget = GetCameraTarget();
			float camNear = GetCameraNear();
			float camFar = GetCameraFar();

			int maskW = 0, maskH = 0;
			GetGraphSize(moonScreen_, &maskW, &maskH);
			float scaleX = static_cast<float>(maskW) / static_cast<float>(screenW);
			float scaleY = static_cast<float>(maskH) / static_cast<float>(screenH);

			SetDrawScreen(moonScreen_);
			ClearDrawScreen();
			ClearDrawScreenZBuffer();
			DrawBox(0, 0, maskW, maskH, GetColor(0, 0, 0), TRUE);

			float left = (screenPos.x - drawRadius) * scaleX;
			float right = (screenPos.x + drawRadius) * scaleX;
			float top = (screenPos.y - drawRadius) * scaleY;
			float bottom = (screenPos.y + drawRadius) * scaleY;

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

			if (moonPSConstBufHandle_.IsValid())
			{
				FLOAT4* pMoon = static_cast<FLOAT4*>(GetBufferShaderConstantBuffer(moonPSConstBufHandle_));
				if (pMoon != nullptr)
				{
					// アルファ値（0.78f * roomFade）とポリゴンサイズは固定のまま、RGBの色だけを補間する
					float r = MOON_WEAK_RGB[0] + (MOON_NORMAL_RGB[0] - MOON_WEAK_RGB[0]) * t;
					float g = MOON_WEAK_RGB[1] + (MOON_NORMAL_RGB[1] - MOON_WEAK_RGB[1]) * t;
					float b = MOON_WEAK_RGB[2] + (MOON_NORMAL_RGB[2] - MOON_WEAK_RGB[2]) * t;

					*pMoon = FLOAT4{ r, g, b, 0.78f * roomFade };
					UpdateShaderConstantBuffer(moonPSConstBufHandle_);
					SetShaderConstantBuffer(moonPSConstBufHandle_, DX_SHADERTYPE_PIXEL, 4);
				}
			}

			DrawPolygon2DToShader(v, 2);
			SetShaderConstantBuffer(-1, DX_SHADERTYPE_PIXEL, 4);
			SetUsePixelShader(-1);

			// 遮蔽
			if (mainModelHandle != -1)
			{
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

				if (doorFrameIdx != -1)
				{
					MV1DrawFrame(mainModelHandle, doorFrameIdx);
				}
				if (mesh0FrameIdx != -1)
				{
					MV1DrawFrame(mainModelHandle, mesh0FrameIdx);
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

			DrawExtendGraph(0, 0, screenW, screenH, moonScreen_, FALSE);

			if (godRayPSHandle_.IsValid())
			{
				int texW = 0, texH = 0;
				GetGraphTextureSize(moonScreen_, &texW, &texH);
				float sw = static_cast<float>(screenW);
				float sh = static_cast<float>(screenH);
				float uvMaxX = (texW > 0) ? (static_cast<float>(maskW) / static_cast<float>(texW)) : 1.0f;
				float uvMaxY = (texH > 0) ? (static_cast<float>(maskH) / static_cast<float>(texH)) : 1.0f;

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

				if (godRayPSConstBufHandle_.IsValid())
				{
					FLOAT4* pRay = static_cast<FLOAT4*>(GetBufferShaderConstantBuffer(godRayPSConstBufHandle_));
					if (pRay != nullptr)
					{
						pRay[0] = FLOAT4{ moonU, moonV, 0.94f, 0.055f };
						pRay[1] = FLOAT4{ 0.96f, 0.75f * roomFade, uvMaxX, uvMaxY };
						UpdateShaderConstantBuffer(godRayPSConstBufHandle_);
						SetShaderConstantBuffer(godRayPSConstBufHandle_, DX_SHADERTYPE_PIXEL, 4);
					}
				}

				DrawPolygon2DToShader(gv, 2);

				SetShaderConstantBuffer(-1, DX_SHADERTYPE_PIXEL, 4);
				SetUsePixelShader(-1);
				SetUseTextureToShader(0, -1);
			}

			SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
			SetUseZBuffer3D(TRUE);
			SetWriteZBuffer3D(TRUE);
		}
	}
	else if (!moonPSHandle_.IsValid())
	{
		DrawString(20, 60, "MoonPS.cso 読み込み失敗", GetColor(255, 80, 80));
	}
}