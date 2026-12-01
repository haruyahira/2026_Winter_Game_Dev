#include "MagicStaff.h"
#include "../../Manager/ResourceManager.h"
#include "../../Utility/AsoUtility.h"

MagicStaff::MagicStaff(void)
	: isVisible_(false)
	, worldMatrix_(MGetIdent())
{
}

MagicStaff::~MagicStaff(void)
{
}

void MagicStaff::Init(void)
{
	SetupMaterialGloss();
}

void MagicStaff::SetupMaterialGloss(void)
{
	if (transform_.modelId == -1) return;

	// BlenderのプリンシプルBSDF（粗さ0.124）のツヤ感を再現
	int matNum = MV1GetMaterialNum(transform_.modelId);
	for (int i = 0; i < matNum; i++)
	{
		MV1SetMaterialSpcColor(transform_.modelId, i, GetColorF(0.9f, 0.9f, 0.9f, 1.0f));
		MV1SetMaterialSpcPower(transform_.modelId, i, 60.0f);
		MV1SetMaterialAmbColor(transform_.modelId, i, GetColorF(0.35f, 0.35f, 0.35f, 1.0f));
	}
}

void MagicStaff::SetWorldMatrix(const MATRIX& mat)
{
	worldMatrix_ = mat;
	if (transform_.modelId != -1)
	{
		MV1SetMatrix(transform_.modelId, worldMatrix_);
	}
	transform_.pos = VTransform(VGet(0.0f, 0.0f, 0.0f), worldMatrix_);
}

void MagicStaff::Update(void)
{
	UpdateComponents();
}

void MagicStaff::Draw(void)
{
	if (!isVisible_ || transform_.modelId == -1) return;

	// 壁へのめり込み防止のためZバッファをクリアして手前に描画
	ClearDrawScreenZBuffer();
	MV1DrawModel(transform_.modelId);

	DrawComponents();
}

VECTOR MagicStaff::GetTipPosition(void) const
{
	// 杖の先端（三日月中心）のローカル座標（長さはモデルに合わせて調整）
	return VTransform(VGet(0.0f, 120.0f, 0.0f), worldMatrix_);
}