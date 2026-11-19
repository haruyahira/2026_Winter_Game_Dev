#include "BossAIComponent.h"
#include "../Charactor/Enemy/BossEnemy.h"

BossAIComponent::BossAIComponent(void)
	: WanderAIComponent(
		(int)BossEnemy::ANIM_TYPE::IDLE,
		(int)BossEnemy::ANIM_TYPE::WALK,
		MOVE_SPEED,
		1)
{
}
