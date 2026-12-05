#include <DxLib.h>
#include "../Utility/AsoUtility.h"
#include "../Manager/SceneManager.h"
#include "../Manager/Camera.h"
#include "../Renderer/ModelMaterial.h"
#include "../Renderer/ModelRenderer.h"
#include "Common/Transform.h"
#include "Planet.h"

Planet::Planet(const Stage::NAME& name, const TYPE& type, const Transform& transform)
{
	name_ = name;
	type_ = type;
	transform_ = transform;
}

Planet::~Planet(void)
{
}

void Planet::Init(void)
{
	// モデル描画用
	material_ = std::make_unique<ModelMaterial>(
		"StdModelVS4.cso", 2,
		"PointLightPS.cso", 4
	);

	// 拡散光
	material_->AddConstBufPS({ 0.0f, 0.0f, 0.0f, 1.0f });

	// 環境光
	material_->AddConstBufPS({ 0.02f, 0.02f, 0.05f, 1.0f });

	// ライトの方向
	VECTOR worldLightDirection = GetLightDirection();
	material_->AddConstBufPS(
		{ worldLightDirection.x, worldLightDirection.y, worldLightDirection.z, 0.0f });

	material_->AddConstBufPS({ 0.0f, 0.0f, 0.0f, 0.0f });

	// カメラ座標
	auto& camera = SceneManager::GetInstance().GetCamera();
	auto cPos = camera.GetPos();
	material_->AddConstBufVS({ cPos.x, cPos.y, cPos.z, 0.0f });

	// フォグ開始・終了距離（暗闇に溶け込ませるなら有効）
	float fogStart;
	float fogEnd;
	GetFogStartEnd(&fogStart, &fogEnd);
	material_->AddConstBufVS({ fogStart, fogEnd, 0.0f, 0.0f });

	renderer_ = std::make_unique<ModelRenderer>(transform_.modelId, *material_);
}

void Planet::Update(void)
{
}

void Planet::Draw(void)
{
	// カメラ座標
	auto& camera = SceneManager::GetInstance().GetCamera();
	auto cPos = camera.GetPos();
	material_->SetConstBufVS(0, { cPos.x, cPos.y, cPos.z, 0.0f });

	renderer_->Draw();
}

void Planet::DrawFrame(int frameIdx)
{
	if (frameIdx == -1) return;

	// カメラ座標
	auto& camera = SceneManager::GetInstance().GetCamera();
	auto cPos = camera.GetPos();
	material_->SetConstBufVS(0, { cPos.x, cPos.y, cPos.z, 0.0f });

	renderer_->DrawFrame(frameIdx);
}