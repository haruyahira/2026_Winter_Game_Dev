#include "PlayerControlComponent.h"

#include <string>
#include <cctype>

#include "AnimationComponent.h"
#include "MouseLookComponent.h"
#include "PhysicsComponent.h"
#include "StaffComponent.h"

#include "Manager/Camera.h"
#include "Manager/InputManager.h"
#include "Manager/NetworkManager.h"
#include "Manager/SceneManager.h"
#include "Object/Charactor/Player/ChantSystem.h"
#include "Object/Charactor/Player/Player.h"
#include "Object/Magic/GenericMagic.h"
#include "Object/Magic/MagicData.h"
#include "Object/Magic/NormalMagic.h"
#include "Object/Magic/SystemMagic.h"
#include "Object/Magic/ZoltraakMagic.h"
#include "Utility/AsoUtility.h"

PlayerControlComponent::PlayerControlComponent(void)
	: chantSystem_(std::make_unique<ChantSystem>())
	, state_(STATE::NONE)
	, playerRotY_(Quaternion())
	, goalQuaRot_(Quaternion())
	, stepRotTime_(0.0f)
	, stepJump_(0.0f)
	, prevState_(STATE::NONE)
	, isFastFlying_(false)
	, activeZoltraak_(nullptr)
{
	stateChanges_.emplace(STATE::NONE, std::bind(&PlayerControlComponent::ChangeStateNone, this));
	stateChanges_.emplace(STATE::PLAY, std::bind(&PlayerControlComponent::ChangeStatePlay, this));
	stateChanges_.emplace(STATE::CHANT, std::bind(&PlayerControlComponent::ChangeStateChant, this));
	stateChanges_.emplace(STATE::FLY, std::bind(&PlayerControlComponent::ChangeStateFly, this));
}

PlayerControlComponent::~PlayerControlComponent(void)
{
}

void PlayerControlComponent::Init(void)
{
	ChangeState(STATE::PLAY);
}

void PlayerControlComponent::Update(void)
{
	if (stateUpdate_)
	{
		stateUpdate_();
	}
}

void PlayerControlComponent::Draw(void)
{
	if (chantSystem_)
	{
		chantSystem_->Draw();
	}
}

void PlayerControlComponent::ChangeState(STATE state)
{
	prevState_ = state_;
	state_ = state;
	isFastFlying_ = false;
	stateChanges_[state_]();
}

void PlayerControlComponent::ChangeStateNone(void)
{
	stateUpdate_ = std::bind(&PlayerControlComponent::UpdateNone, this);
	if (owner_)
	{
		if (auto physics = owner_->GetComponent<PhysicsComponent>())
		{
			physics->SetGravityEnabled(false);
		}
	}
}

void PlayerControlComponent::ChangeStatePlay(void)
{
	stateUpdate_ = std::bind(&PlayerControlComponent::UpdatePlay, this);
	if (owner_)
	{
		if (auto physics = owner_->GetComponent<PhysicsComponent>())
		{
			physics->SetGravityEnabled(true);
		}
	}
}

void PlayerControlComponent::ChangeStateChant(void)
{
	stateUpdate_ = std::bind(&PlayerControlComponent::UpdateChant, this);

	if (owner_)
	{
		if (auto physics = owner_->GetComponent<PhysicsComponent>())
		{
			physics->movePow_ = AsoUtility::VECTOR_ZERO;

			// 飛行中から詠唱に入った場合のみ無重力（ホバリング）にする
			if (prevState_ == STATE::FLY)
			{
				physics->jumpPow_ = AsoUtility::VECTOR_ZERO;
				physics->SetGravityEnabled(false);
			}
			else
			{
				physics->SetGravityEnabled(true);
			}
		}
		if (auto anim = owner_->GetComponent<AnimationComponent>())
		{
			anim->Play((int)ANIM_TYPE::WARP_PAUSE);
		}
	}

	chantSystem_->SetHintText("【Enter/左ｸﾘｯｸ】発動 / 【Tab】取消\n攻撃: fire ball 等 / 再起: retry / 帰還: title");
	chantSystem_->Start();
}

void PlayerControlComponent::ChangeStateFly(void)
{
	stateUpdate_ = std::bind(&PlayerControlComponent::UpdateFly, this);
	if (owner_)
	{
		if (auto physics = owner_->GetComponent<PhysicsComponent>())
		{
			physics->movePow_ = AsoUtility::VECTOR_ZERO;
			physics->jumpPow_ = AsoUtility::VECTOR_ZERO;
			physics->SetGravityEnabled(false);
		}

		// 詠唱からの復帰時は上にワープさせない（無限に上昇してしまうのを防ぐ）
		if (prevState_ != STATE::CHANT)
		{
			owner_->transform_.pos.y += FLY_START_OFFSET_Y;
		}
	}
	flyTime_ = 0.0f;
}

void PlayerControlComponent::UpdateNone(void)
{
}

void PlayerControlComponent::UpdatePlay(void)
{
	if (!owner_) return;

	if (Player* player = dynamic_cast<Player*>(owner_))
	{
		if (player->IsDead() || player->IsEventLocked())
		{
			if (auto physics = owner_->GetComponent<PhysicsComponent>())
			{
				physics->movePow_ = AsoUtility::VECTOR_ZERO;
				physics->SetGravityEnabled(true);
			}
			return;
		}
	}

	if (InputManager::GetInstance().IsTrgDown(KEY_INPUT_Q))
	{
		ChangeState(STATE::FLY);
		return;
	}

	if (auto physics = owner_->GetComponent<PhysicsComponent>())
	{
		physics->SetGravityEnabled(true);

		// フリーカメラ時入力を無視
		if (!mainCamera.IsActive())
		{
			physics->movePow_ = AsoUtility::VECTOR_ZERO;
			return;
		}
	}

	Rotate();
	owner_->transform_.quaRot = playerRotY_;

	ProcessMove();
	ProcessJump();
	ProcessAttack();
	ProcessDefense();
}

void PlayerControlComponent::UpdateChant(void)
{
	if (!owner_) return;

	if (Player* player = dynamic_cast<Player*>(owner_))
	{
		if (player->IsDead() || player->IsEventLocked())
		{
			chantSystem_->Cancel();
			ChangeState(STATE::PLAY);
			return;
		}
	}

	isFastFlying_ = false;
	Rotate();
	owner_->transform_.quaRot = playerRotY_;

	auto& ins = InputManager::GetInstance();

	// 戻るべき状態をチェック
	bool isFlyChant = (prevState_ == STATE::FLY);
	STATE returnState = isFlyChant ? STATE::FLY : STATE::PLAY;

	if (ins.IsTrgDown(KEY_INPUT_TAB))
	{
		chantSystem_->Cancel();
		ChangeState(returnState);
		return;
	}

	// =================================================================
	// 詠唱中の矢印キー（↑↓←→）移動処理（通常時と同じ速度）
	// =================================================================
	if (auto physics = owner_->GetComponent<PhysicsComponent>())
	{
		physics->movePow_ = AsoUtility::VECTOR_ZERO;

		if (mainCamera.IsActive())
		{
			VECTOR dir = AsoUtility::VECTOR_ZERO;
			Quaternion moveRot = isFlyChant ? mainCamera.GetQuaRot() : mainCamera.GetQuaRotOutX();

			if (ins.IsNew(KEY_INPUT_UP)) { dir = VAdd(dir, moveRot.GetForward()); }
			if (ins.IsNew(KEY_INPUT_DOWN)) { dir = VAdd(dir, moveRot.GetBack()); }
			if (ins.IsNew(KEY_INPUT_RIGHT)) { dir = VAdd(dir, moveRot.GetRight()); }
			if (ins.IsNew(KEY_INPUT_LEFT)) { dir = VAdd(dir, moveRot.GetLeft()); }

			if (isFlyChant)
			{
				physics->jumpPow_ = AsoUtility::VECTOR_ZERO;
				if (ins.IsNew(KEY_INPUT_PGUP)) { dir = VAdd(dir, AsoUtility::DIR_U); }
				if (ins.IsNew(KEY_INPUT_PGDN)) { dir = VAdd(dir, AsoUtility::DIR_D); }
			}

			if (!AsoUtility::EqualsVZero(dir))
			{
				dir = AsoUtility::VNormalize(dir);
				float dtScale = SceneManager::GetInstance().GetDeltaTime() * BASE_FPS;
				bool isShift = ins.IsNew(KEY_INPUT_RSHIFT) || ins.IsNew(KEY_INPUT_LSHIFT);

				if (isFlyChant)
				{
					// 飛行時と同じ速度（Shiftで高速飛行）
					isFastFlying_ = isShift;
					physics->speed_ = isFastFlying_ ? (Player::FLY_SPEED * FAST_FLY_SPEED_MULT) : Player::FLY_SPEED;
				}
				else
				{
					// 地上時と同じ速度（Shiftでダッシュ）
					physics->speed_ = isShift ? Player::RUN_SPEED : Player::WALK_SPEED;
				}

				physics->moveDir_ = dir;
				physics->movePow_ = VScale(dir, physics->speed_ * dtScale);
			}
		}
	}

	chantSystem_->Update();

	if (chantSystem_->IsFinished())
	{
		std::string spell = chantSystem_->GetNormalizedSpell();

		if (SystemMagic::Execute(spell))
		{
			chantSystem_->Cancel();
			return;
		}

		if (MagicDatabase::IsValidSpell(spell))
		{
			if (Player* player = dynamic_cast<Player*>(owner_))
			{
				player->StartCasting(spell);
			}
		}

		chantSystem_->Cancel();
		ChangeState(returnState);
	}
}

void PlayerControlComponent::UpdateFly(void)
{
	if (!owner_) return;

	if (Player* player = dynamic_cast<Player*>(owner_))
	{
		if (player->IsDead() || player->IsEventLocked())
		{
			ChangeState(STATE::PLAY);
			return;
		}
	}

	isFastFlying_ = false;
	auto& ins = InputManager::GetInstance();

	if (ins.IsTrgDown(KEY_INPUT_Q))
	{
		ChangeState(STATE::PLAY);
		return;
	}

	// 一般攻撃魔法
	if (ins.IsTrgMouseLeft())
	{
		ProcessMagic("normalattack");
	}

	if (!mainCamera.IsActive())
	{
		if (auto physics = owner_->GetComponent<PhysicsComponent>())
		{
			physics->movePow_ = AsoUtility::VECTOR_ZERO;
		}
		return;
	}

	// 飛行中もTABキーで詠唱開始
	if (ins.IsTrgDown(KEY_INPUT_TAB))
	{
		ChangeState(STATE::CHANT);
		return;
	}

	VECTOR dir = AsoUtility::VECTOR_ZERO;
	Quaternion cameraRot = mainCamera.GetQuaRot();

	if (ins.IsNew(KEY_INPUT_W)) { dir = VAdd(dir, cameraRot.GetForward()); }
	if (ins.IsNew(KEY_INPUT_S)) { dir = VAdd(dir, cameraRot.GetBack()); }
	if (ins.IsNew(KEY_INPUT_D)) { dir = VAdd(dir, cameraRot.GetRight()); }
	if (ins.IsNew(KEY_INPUT_A)) { dir = VAdd(dir, cameraRot.GetLeft()); }

	if (ins.IsNew(KEY_INPUT_SPACE)) { dir = VAdd(dir, AsoUtility::DIR_U); }
	if (ins.IsNew(KEY_INPUT_LCONTROL)) { dir = VAdd(dir, AsoUtility::DIR_D); }

	if (auto physics = owner_->GetComponent<PhysicsComponent>())
	{
		physics->jumpPow_ = AsoUtility::VECTOR_ZERO;
		physics->movePow_ = AsoUtility::VECTOR_ZERO;

		if (!AsoUtility::EqualsVZero(dir))
		{
			dir = AsoUtility::VNormalize(dir);
			float dtScale = SceneManager::GetInstance().GetDeltaTime() * BASE_FPS;

			// 直接ワープするのではなく、物理エンジンに移動量(3D方向)を渡す
			isFastFlying_ = ins.IsNew(KEY_INPUT_RSHIFT) || ins.IsNew(KEY_INPUT_LSHIFT);
			physics->speed_ = isFastFlying_ ? (Player::FLY_SPEED * FAST_FLY_SPEED_MULT) : Player::FLY_SPEED;
			physics->movePow_ = VScale(dir, physics->speed_ * dtScale);
		}
	}

	// プレイヤーの体の向き（とカプセル当たり判定）を進行方向に傾ける
	owner_->transform_.quaRot = cameraRot;

	flyTime_ += SceneManager::GetInstance().GetDeltaTime();
}

void PlayerControlComponent::ProcessMove(void)
{
	if (!owner_) return;
	auto physics = owner_->GetComponent<PhysicsComponent>();
	auto anim = owner_->GetComponent<AnimationComponent>();
	if (!physics || !anim) return;

	auto& ins = InputManager::GetInstance();
	physics->movePow_ = AsoUtility::VECTOR_ZERO;

	Quaternion cameraRot = mainCamera.GetQuaRotOutX();
	VECTOR dir = AsoUtility::VECTOR_ZERO;

	if (ins.IsNew(KEY_INPUT_W)) { dir = VAdd(dir, cameraRot.GetForward()); }
	if (ins.IsNew(KEY_INPUT_S)) { dir = VAdd(dir, cameraRot.GetBack()); }
	if (ins.IsNew(KEY_INPUT_D)) { dir = VAdd(dir, cameraRot.GetRight()); }
	if (ins.IsNew(KEY_INPUT_A)) { dir = VAdd(dir, cameraRot.GetLeft()); }

	if (!AsoUtility::EqualsVZero(dir) && (physics->isJump_ || IsEndLanding()))
	{
		dir = AsoUtility::VNormalize(dir);

		float dtScale = SceneManager::GetInstance().GetDeltaTime() * BASE_FPS;
		bool isRun = ins.IsNew(KEY_INPUT_RSHIFT) || ins.IsNew(KEY_INPUT_LSHIFT);

		physics->speed_ = isRun ? Player::RUN_SPEED : Player::WALK_SPEED;
		physics->moveDir_ = dir;
		physics->movePow_ = VScale(dir, physics->speed_ * dtScale);

		if (!physics->isJump_ && IsEndLanding())
		{
			anim->Play(isRun ? (int)ANIM_TYPE::FAST_RUN : (int)ANIM_TYPE::RUN);
		}
	}
	else
	{
		if (!physics->isJump_ && IsEndLanding())
		{
			anim->Play((int)ANIM_TYPE::IDLE);
		}
	}
}

void PlayerControlComponent::ProcessJump(void)
{
	if (!owner_) return;
	auto physics = owner_->GetComponent<PhysicsComponent>();
	auto anim = owner_->GetComponent<AnimationComponent>();
	if (!physics || !anim) return;

	auto& scnMng = SceneManager::GetInstance();
	bool isHit = CheckHitKey(KEY_INPUT_SPACE);

	if (isHit && (physics->isJump_ || IsEndLanding()))
	{
		if (!physics->isJump_)
		{
			anim->Play((int)ANIM_TYPE::JUMP, true, Player::ANIM_JUMP_START, Player::ANIM_JUMP_LOOP_END);
			anim->SetEndLoop(Player::ANIM_JUMP_LOOP_START, Player::ANIM_JUMP_LOOP_END, Player::ANIM_JUMP_BLEND);
		}
		physics->isJump_ = true;
		stepJump_ += scnMng.GetDeltaTime();
		if (stepJump_ < Player::TIME_JUMP_IN)
		{
			physics->jumpPow_ = VScale(AsoUtility::DIR_U, Player::POW_JUMP);
		}
	}

	if (!isHit)
	{
		stepJump_ = Player::TIME_JUMP_IN;
	}
}

void PlayerControlComponent::ProcessDefense(void)
{
}

void PlayerControlComponent::ProcessAttack(void)
{
	auto& ins = InputManager::GetInstance();
	float deltaTime = SceneManager::GetInstance().GetDeltaTime();

	if (stepRotTime_ > 0.0f)
	{
		stepRotTime_ -= deltaTime;
	}

	if (ins.IsTrgDown(KEY_INPUT_TAB))
	{
		ChangeState(STATE::CHANT);
	}

	// 一般攻撃
	if (ins.IsTrgMouseLeft())
	{
		ProcessMagic("normalattack");
	}
}

void PlayerControlComponent::ProcessMagic(const std::string& spellName)
{
	if (!owner_) return;
	if (!MagicDatabase::IsValidSpell(spellName)) return;

	MagicData data = MagicDatabase::GetData(spellName);

	// 一般攻撃（StartCastingを経由しない即時発動魔法）の魔力消費（不足時はHP消費）
	if (spellName == "normalattack")
	{
		if (Player* player = dynamic_cast<Player*>(owner_))
		{
			if (!player->ConsumeMana(data.manaCost))
			{
				return;
			}
		}
	}

	VECTOR cPos = mainCamera.GetPos();
	VECTOR cTarget = mainCamera.GetTargetPos();
	VECTOR cDir = VNorm(VSub(cTarget, cPos));

	Transform spawnTrans = owner_->transform_;
	spawnTrans.quaRot = playerRotY_;

	std::unique_ptr<GenericMagic> magic;

	if (data.name == "zoltraak")
	{
		spawnTrans.pos = VAdd(cPos, VScale(cDir, data.spawnDistance));
		spawnTrans.pos.y += MAGIC_SPAWN_OFFSET_Y;
		auto zoltraak = std::make_unique<ZoltraakMagic>(data);
		activeZoltraak_ = zoltraak.get();
		magic = std::move(zoltraak);
	}
	else if (data.name == "normalattack")
	{
		// 狙っている画面中央（白い点）の先の目標点
		VECTOR aimPoint = VAdd(cPos, VScale(cDir, NormalMagic::END_DISTANCE));

		// 杖を構えているなら杖の先端から、構えていなければカメラ前方から発射
		auto staff = owner_->GetComponent<StaffComponent>();
		if (staff && staff->IsAiming())
		{
			spawnTrans.pos = staff->GetTipPosition();
		}
		else
		{
			spawnTrans.pos = VAdd(cPos, VScale(cDir, data.spawnDistance));
			spawnTrans.pos.y += NORMAL_MAGIC_SPAWN_OFFSET_Y;
		}

		cDir = VNorm(VSub(aimPoint, spawnTrans.pos));
		magic = std::make_unique<NormalMagic>(data);
	}
	else
	{
		spawnTrans.pos = VAdd(cPos, VScale(cDir, data.spawnDistance));
		spawnTrans.pos.y += MAGIC_SPAWN_OFFSET_Y;
		magic = std::make_unique<GenericMagic>(data);
	}

	magic->Init();
	magic->Fire(spawnTrans, cDir);

	// ネットワーク経由で味方画面にも同じ魔法を出現させる
	NetworkManager::GetInstance().SendMagicSpawn(spellName, spawnTrans.pos, cDir);

	if (spawnActorFunc_)
	{
		spawnActorFunc_(std::move(magic));
	}
}

void PlayerControlComponent::StopActiveZoltraak(void)
{
	if (activeZoltraak_)
	{
		activeZoltraak_->ForceEnd();
		activeZoltraak_ = nullptr;
	}
}

void PlayerControlComponent::SetGoalRotate(double rotRad)
{
	VECTOR cameraRot = mainCamera.GetAngles();
	goalQuaRot_ = Quaternion::AngleAxis((double)cameraRot.y + rotRad, AsoUtility::AXIS_Y);
}

void PlayerControlComponent::Rotate(void)
{
	playerRotY_ = mainCamera.GetQuaRotOutX();
	goalQuaRot_ = playerRotY_;
}

void PlayerControlComponent::OnLanding(void)
{
	if (!owner_) return;
	auto physics = owner_->GetComponent<PhysicsComponent>();
	auto anim = owner_->GetComponent<AnimationComponent>();

	stepJump_ = 0.0f;
	if (physics && physics->isJump_)
	{
		if (anim)
		{
			anim->Play((int)ANIM_TYPE::JUMP, false, Player::ANIM_LANDING_START, Player::ANIM_LANDING_END, false, true);
		}
	}
	if (physics)
	{
		physics->isJump_ = false;
	}
}

bool PlayerControlComponent::IsEndLanding(void)
{
	if (!owner_) return true;
	auto anim = owner_->GetComponent<AnimationComponent>();
	if (!anim) return true;
	if (anim->GetPlayType() != (int)ANIM_TYPE::JUMP) return true;
	if (anim->IsEnd()) return true;
	return false;
}