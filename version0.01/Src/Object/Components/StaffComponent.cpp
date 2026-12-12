#include "StaffComponent.h"

#include "Manager/Camera.h"
#include "Manager/ResourceManager.h"
#include "Manager/SceneManager.h"
#include "Renderer/ModelMaterial.h"
#include "Renderer/ModelRenderer.h"

StaffComponent::StaffComponent(void)
	: modelId_(-1)
	, isAiming_(false)
	, aimRate_(0.0f)
	, offsetPos_(AIM_OFFSET_POS)
	, offsetRot_(AIM_OFFSET_ROT)
	, scale_(STAFF_SCALE)
	, worldMatrix_(MGetIdent())
{
}

StaffComponent::~StaffComponent(void)
{
	if (modelId_ != -1)
	{
		MV1DeleteModel(modelId_);
		modelId_ = -1;
	}
}

void StaffComponent::Init(void)
{
	modelId_ = ResourceManager::GetInstance().LoadModelDuplicate(ResourceManager::SRC::MAGIC_STAFF);
	if (modelId_ == -1) return;

	MV1SetUseVertDifColor(modelId_, FALSE);
	MV1SetUseVertSpcColor(modelId_, FALSE);

	// マテリアル自体の拡散色も水色に設定（標準パイプライン用・念のため）
	int matNum = MV1GetMaterialNum(modelId_);
	for (int i = 0; i < matNum; ++i)
	{
		MV1SetMaterialDifColor(modelId_, i, GetColorF(0.45f, 0.85f, 1.00f, 1.0f));
		MV1SetMaterialAmbColor(modelId_, i, GetColorF(0.35f, 0.75f, 0.95f, 1.0f));
	}

	material_ = std::make_unique<ModelMaterial>(
		"StdModelVS4.cso", 2,
		"PointLightPS.cso", 4
	);

	// PS定数バッファ（シェーダー側に直接「水色」の拡散光・環境光を渡す）
	// 0番目：拡散光カラー（ライトが当たった時のベースの水色）
	material_->AddConstBufPS({ 0.45f, 0.85f, 1.00f, 1.0f });
	// 1番目：環境光カラー（暗闇でも見える淡い水色）
	material_->AddConstBufPS({ 0.25f, 0.52f, 0.68f, 1.0f });

	VECTOR worldLightDirection = GetLightDirection();
	material_->AddConstBufPS({ worldLightDirection.x, worldLightDirection.y, worldLightDirection.z, 0.0f });
	material_->AddConstBufPS({ 0.0f, 0.0f, 0.0f, 0.0f });

	// VS定数バッファ（カメラ座標・フォグ）
	auto& camera = SceneManager::GetInstance().GetCamera();
	auto cPos = camera.GetPos();
	material_->AddConstBufVS({ cPos.x, cPos.y, cPos.z, 0.0f });

	float fogStart, fogEnd;
	GetFogStartEnd(&fogStart, &fogEnd);
	material_->AddConstBufVS({ fogStart, fogEnd, 0.0f, 0.0f });

	renderer_ = std::make_unique<ModelRenderer>(modelId_, *material_);
}

void StaffComponent::SetOffset(const VECTOR& pos, const VECTOR& rotRad, float scale)
{
	offsetPos_ = pos;
	offsetRot_ = rotRad;
	scale_ = scale;
}

void StaffComponent::Update(void)
{
	if (modelId_ == -1) return;

	float dt = SceneManager::GetInstance().GetDeltaTime();

	if (isAiming_)
	{
		aimRate_ += AIM_SPEED * dt;
		if (aimRate_ > 1.0f) aimRate_ = 1.0f;
	}
	else
	{
		aimRate_ -= AIM_SPEED * dt;
		if (aimRate_ < 0.0f) aimRate_ = 0.0f;
	}
}

void StaffComponent::Draw(void)
{
	if (modelId_ == -1 || aimRate_ <= 0.0f || !renderer_) return;

	float ease = 1.0f - (1.0f - aimRate_) * (1.0f - aimRate_);
	VECTOR curPos = offsetPos_;
	curPos.y -= (1.0f - ease) * 30.0f;

	VECTOR curRot = offsetRot_;
	curRot.x -= (1.0f - ease) * 0.5f;

	MATRIX localMat = MGetScale(VGet(scale_, scale_, scale_));
	localMat = MMult(localMat, MGetRotX(curRot.x));
	localMat = MMult(localMat, MGetRotY(curRot.y));
	localMat = MMult(localMat, MGetRotZ(curRot.z));
	localMat = MMult(localMat, MGetTranslate(curPos));

	MATRIX camWorldMat = MInverse(GetCameraViewMatrix());
	worldMatrix_ = MMult(localMat, camWorldMat);
	MV1SetMatrix(modelId_, worldMatrix_);

	auto& camera = SceneManager::GetInstance().GetCamera();
	auto cPos = camera.GetPos();
	material_->SetConstBufVS(0, { cPos.x, cPos.y, cPos.z, 0.0f });

	ClearDrawScreenZBuffer();
	renderer_->Draw();

	DrawReticle();
}

VECTOR StaffComponent::GetTipPosition(void) const
{
	return VTransform(VGet(0.0f, 120.0f, 0.0f), worldMatrix_);
}

void StaffComponent::DrawReticle(void)
{
	int screenW = 0, screenH = 0;
	GetDrawScreenSize(&screenW, &screenH);
	int cx = screenW / 2;
	int cy = screenH / 2;

	int alpha = static_cast<int>(255.0f * aimRate_);
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);

	DrawCircle(cx, cy, 4, GetColor(0, 0, 0), TRUE);
	DrawCircle(cx, cy, 2, GetColor(255, 255, 255), TRUE);

	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}