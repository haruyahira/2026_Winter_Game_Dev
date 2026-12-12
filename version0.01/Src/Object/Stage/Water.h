#pragma once
#include <DxLib.h>

#include "Object/Common/AutoHandle.h"

class LightManager;

class Water
{
public:
	static constexpr float DEFAULT_WATER_Y = 50.0f;
	static constexpr VECTOR BOSS_CENTER = { 0.0f, DEFAULT_WATER_Y, 115000.0f };
	static constexpr float HALF_SIZE = 40000.0f;

	Water(void);
	~Water(void);

	void Init(void);
	void Draw(LightManager& lightManager, float step, bool canRender) const;

	// ゾルトラークの反射情報をセットする（毎フレーム更新）
	void SetBeamReflection(bool isActive, const VECTOR& startPos, const VECTOR& endPos, float intensity = 1.0f);

private:
	AutoHandle<DeleteShader> waterVSHandle_;
	AutoHandle<DeleteShader> waterPSHandle_;
	AutoHandle<DeleteShaderConstantBuffer> waterVSConstBufHandle_;
	AutoHandle<DeleteShaderConstantBuffer> waterPSConstBufHandle_;
	float waterY_;

	// ビーム反射用パラメータ
	bool isBeamActive_;
	VECTOR beamStartPos_;
	VECTOR beamEndPos_;
	float beamIntensity_;
};