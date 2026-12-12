#pragma once
#include <vector>

#include <DxLib.h>

#include "Object/Common/AutoHandle.h"

class Planet;

class StageDissolveComponent
{
public:
	// 定数バッファ設定
	static constexpr int CONST_BUF_FLOAT4_COUNT = 2;
	static constexpr int DOOR_CONST_BUF_SLOT = 6;
	static constexpr int DISSOLVE_CONST_BUF_SLOT = 7;

	// デフォルトバウンディング値
	static constexpr float DEFAULT_DOOR_MAX_Z = 65000.0f;
	static constexpr float DEFAULT_MESH0_MIN_Y = -500.0f;
	static constexpr float DEFAULT_MESH0_MAX_Y = 4000.0f;
	static constexpr float BOUNDS_INIT_LIMIT = 1.0e9f;

	// ディゾルブ進行度・速度（1秒あたり）
	static constexpr float DISSOLVE_START_VALUE = 0.0f;
	static constexpr float DISSOLVE_PHASE1_END = 1.0f;
	static constexpr float DISSOLVE_COMPLETE_VALUE = 2.0f;
	static constexpr float DISSOLVE_PHASE1_SPEED_PER_SEC = 0.48f;
	static constexpr float DISSOLVE_PHASE2_SPEED_PER_SEC = 0.408f;

	// ディゾルブ高さ範囲オフセット・進行カーブ定数
	static constexpr float DISSOLVE_START_OFFSET_Y = -120.0f;
	static constexpr float DISSOLVE_END_OFFSET_Y = 250.0f;
	static constexpr float SOLID_PROGRESS_DELAY = 0.9f;
	static constexpr float SOLID_PROGRESS_RANGE = 1.1f;

	// シェーダー定数パラメータ
	static constexpr float DOOR_PORTAL_PARAM_Z = 120.0f;
	static constexpr float DISSOLVE_MODE_OFF = 0.0f;
	static constexpr float DISSOLVE_MODE_ON = 1.0f;
	static constexpr FLOAT4 DISSOLVE_SHADER_PARAMS = { 0.25f, 0.85f, 1.0f, 2.5f };

	StageDissolveComponent(void);
	~StageDissolveComponent(void);

	// 定数バッファ生成と Door / Mesh_0 のワールドバウンディング取得
	void Init(int mainModelHandle, int doorFrameIdx, int mesh0FrameIdx);

	// ディゾルブ演出を開始する（0.0f → 2.0f へ自動進行）
	void StartDissolve(void);

	// ディゾルブ進行度の更新（完了状態が変化した場合は true を返す）
	bool Update(void);

	// 通常ステージ描画用の定数バッファ (b6: 扉, b7: ディゾルブ無効) をバインドする
	void BindNormalPass(float doorOpenRatio, float step) const;

	// Mesh_0 専用の二段階ディゾルブ描画を実行する（両面カリング切替・後始末込み）
	void DrawDissolveMesh(Planet& mainPlanet, int mainModelHandle, int mesh0FrameIdx, float step) const;

	bool IsDissolving(void) const { return isDissolving_; }
	bool IsComplete(void) const { return dissolveThresholdY_ >= DISSOLVE_COMPLETE_VALUE; }
	float GetDoorMaxZ(void) const { return doorMaxZ_; }

private:
	AutoHandle<DeleteShaderConstantBuffer> doorConstBufHandle_;     // 扉ポータル用
	AutoHandle<DeleteShaderConstantBuffer> dissolveConstBufHandle_; // ディゾルブ用

	VECTOR doorMin_;
	VECTOR doorMax_;
	float doorMaxZ_;

	float dissolveThresholdY_;
	bool isDissolving_;
	float mesh0MinY_;
	float mesh0MaxY_;

	void CalcFrameBounds(int modelHandle, int rootFrameIdx, VECTOR& outMin, VECTOR& outMax, bool& outHasMesh) const;
};