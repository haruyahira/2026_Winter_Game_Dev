#pragma once
#include "WanderAIComponent.h"

class BossAIComponent : public WanderAIComponent
{
public:
	static constexpr float MOVE_SPEED = 2.0f;

	BossAIComponent(void);
	~BossAIComponent(void) override = default;
};
