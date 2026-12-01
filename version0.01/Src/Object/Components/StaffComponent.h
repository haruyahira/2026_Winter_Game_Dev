#pragma once
#include <memory>
#include <DxLib.h>
#include "../Component.h"

class ModelMaterial;
class ModelRenderer;

class StaffComponent : public Component
{
public:
	static constexpr VECTOR AIM_OFFSET_POS = { 0.0f, -85.0f, 0.0f };
	static constexpr VECTOR AIM_OFFSET_ROT = { DX_PI_F * 0.45f, 0.0f, 0.0f };
	static constexpr float STAFF_SCALE = 3.0f;
	static constexpr float AIM_SPEED = 8.0f;

	StaffComponent(void);
	~StaffComponent(void) override;

	void Init(void) override;
	void Update(void) override;
	void Draw(void) override;

	void SetAiming(bool isAiming) { isAiming_ = isAiming; }
	bool IsAiming(void) const { return isAiming_; }

	VECTOR GetTipPosition(void) const;
	void DrawReticle(void);
	void SetOffset(const VECTOR& pos, const VECTOR& rotRad, float scale);

private:
	int modelId_;
	bool isAiming_;
	float aimRate_;

	VECTOR offsetPos_;
	VECTOR offsetRot_;
	float scale_;
	MATRIX worldMatrix_;

	// Planetと同じライトシェーダー描画用
	std::unique_ptr<ModelMaterial> material_;
	std::unique_ptr<ModelRenderer> renderer_;
};