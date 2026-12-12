#pragma once
#include <DxLib.h>

#include "Object/Common/AutoHandle.h"

class LightManager;

class Moon
{
public:
	// 月のデフォルトワールド座標
	static constexpr VECTOR DEFAULT_MOON_POS = { 12000.0f, 43000.0f, 150000.0f };

	// 月光（主光源）の到達半径と色
	static constexpr float MOON_LIGHT_RANGE = 1300000.0f;
	static constexpr COLOR_F MOON_LIGHT_COLOR = { 2.4f, 2.15f, 1.7f, 1.0f };

	// 月光の照り返し（補助光）のオフセット高さ・到達半径・色
	static constexpr float MOON_BOUNCE_HEIGHT_OFFSET = 2500.0f;
	static constexpr float MOON_BOUNCE_LIGHT_RANGE = MOON_LIGHT_RANGE / 3.0f;
	static constexpr COLOR_F MOON_BOUNCE_LIGHT_COLOR = { 0.65f, 0.80f, 1.25f, 1.0f };

	// 月のRGB色のみの変更（薄い青銀色 → 本来の黄金白色）
	static constexpr float MOON_WEAK_RGB[3] = { 0.52f, 0.58f, 0.72f };
	static constexpr float MOON_NORMAL_RGB[3] = { 0.98f, 0.94f, 0.82f };

	// 薄い月状態のステージライト倍率
	static constexpr float MOON_WEAK_LIGHT_SCALE = 0.15f;

	Moon(void);
	~Moon(void);

	void Init(void);

	// 月光と照り返しポイントを LightManager に登録する
	void RegisterLights(LightManager& lightManager) const;

	// 満月と光芒（ゴッドレイ）の描画（Door と Mesh_0 で遮蔽）
	void Draw(int mainModelHandle, int doorFrameIdx, int mesh0FrameIdx, float doorOpenRatio, float doorMaxZ) const;

	// 0.0f（薄い色の月） ～ 1.0f（本来の色の月）で状態を設定
	void SetIntensity(float intensity) { intensity_ = intensity; }
	float GetIntensity(void) const { return intensity_; }

	const VECTOR& GetWorldPos(void) const { return moonWorldPos_; }

private:
	float intensity_ = 1.0f;

	VECTOR moonWorldPos_;

	AutoHandle<DeleteShader> moonPSHandle_;
	AutoHandle<DeleteShader> godRayPSHandle_;
	AutoHandle<DeleteShaderConstantBuffer> moonPSConstBufHandle_;
	AutoHandle<DeleteShaderConstantBuffer> godRayPSConstBufHandle_;
	AutoHandle<DeleteGraph> moonDummyTex_;
	AutoHandle<DeleteGraph> moonScreen_;
};