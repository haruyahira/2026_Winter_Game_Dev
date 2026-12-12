#pragma once
#include "Object/Charactor/CharactorBase.h"

class RemotePlayer : public CharactorBase
{
public:
	RemotePlayer(void);
	~RemotePlayer(void) override;

	void Update(void) override;
	void Draw(void) override;

	// ネットワークから受信した座標・回転・アニメーションを反映
	void ApplyNetworkState(const VECTOR& pos, const VECTOR& rot, int animType);

protected:
	void InitDetail(void) override;

private:
	void InitAnimation(void);
	int currentAnimType_ = -1;
};