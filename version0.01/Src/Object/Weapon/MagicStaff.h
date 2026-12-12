#pragma once
#include "Object/ActorBase.h"

class MagicStaff : public ActorBase
{
public:
	MagicStaff(void);
	~MagicStaff(void) override;

	void Init(void) override;
	void Update(void) override;
	void Draw(void) override;

	void SetWorldMatrix(const MATRIX& mat);
	void SetVisible(bool isVisible) { isVisible_ = isVisible; }
	VECTOR GetTipPosition(void) const;

private:
	bool isVisible_;
	MATRIX worldMatrix_;

	void SetupMaterialGloss(void);
};