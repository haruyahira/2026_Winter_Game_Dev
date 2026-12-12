#pragma once
#include <functional>
#include <map>
#include <memory>

#include <DxLib.h>

#include "Component.h"

#include "Common/Quaternion.h"
#include "Object/Charactor/Player/Player.h"

class ChantSystem;
class ActorBase;
class ZoltraakMagic;

class PlayerControlComponent : public Component
{
public:
	using STATE = Player::STATE;
	using ANIM_TYPE = Player::ANIM_TYPE;

	// 基準フレームレート（速度スケール換算用）
	static constexpr float BASE_FPS = 60.0f;

	// 飛行開始時のY座標浮上オフセット
	static constexpr float FLY_START_OFFSET_Y = 5.0f;

	// 高速飛行時の速度倍率
	static constexpr float FAST_FLY_SPEED_MULT = 1.5f;

	// 魔法生成位置の高さオフセット
	static constexpr float MAGIC_SPAWN_OFFSET_Y = -50.0f;
	static constexpr float NORMAL_MAGIC_SPAWN_OFFSET_Y = -30.0f;

	PlayerControlComponent(void);
	~PlayerControlComponent(void) override;

	void Init(void) override;
	void Update(void) override;
	void Draw(void) override;
	void ProcessMagic(const std::string& spellName);
	void StopActiveZoltraak(void);

	void OnLanding(void);

	void SetSpawnFunc(std::function<void(std::unique_ptr<ActorBase>)> func)
	{
		spawnActorFunc_ = func;
	}
	STATE GetState() const { return state_; }
	float GetFlyTime() const { return flyTime_; }
	bool IsFastFlying() const { return isFastFlying_; }

private:
	std::unique_ptr<ChantSystem> chantSystem_;

	STATE state_;
	STATE prevState_;
	std::map<STATE, std::function<void(void)>> stateChanges_;
	std::function<void(void)> stateUpdate_;

	std::function<void(std::unique_ptr<ActorBase>)> spawnActorFunc_;
	ZoltraakMagic* activeZoltraak_ = nullptr;

	Quaternion playerRotY_;
	Quaternion goalQuaRot_;
	float stepRotTime_;
	float stepJump_;
	float flyTime_ = 0.0f;
	bool isFastFlying_ = false;

	void ChangeState(STATE state);
	void ChangeStateNone(void);
	void ChangeStatePlay(void);
	void ChangeStateChant(void);
	void ChangeStateFly(void);

	void UpdateNone(void);
	void UpdatePlay(void);
	void UpdateChant(void);
	void UpdateFly(void);

	void ProcessMove(void);
	void ProcessJump(void);
	void ProcessDefense(void);
	void ProcessAttack(void);

	void SetGoalRotate(double rotRad);
	void Rotate(void);
	bool IsEndLanding(void);
};