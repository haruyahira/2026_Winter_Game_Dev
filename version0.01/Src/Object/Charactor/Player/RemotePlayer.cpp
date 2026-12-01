#include "RemotePlayer.h"
#include "Player.h"
#include "../../../Application.h"
#include "../../../Utility/AsoUtility.h"
#include "../../Components/AnimationComponent.h"
#include "../../Components/PhysicsComponent.h"

RemotePlayer::RemotePlayer(void)
{
}

RemotePlayer::~RemotePlayer(void)
{
}

void RemotePlayer::InitDetail(void)
{
	// プレイヤーと同じモデル・スケール・初期軸でセットアップ（描画はONのままにする）
	LoadAndSetupModel(ResourceManager::SRC::PLAYER, Player::INIT_SCALE, Player::INIT_POSITION, Player::INIT_AXIS);
	SetupCapsule(Player::CAPSULE_TOP, Player::CAPSULE_BOTTOM, Player::CAPSULE_RADIUS);
	InitAnimation();
}

void RemotePlayer::InitAnimation(void)
{
	if (!animComp_) return;
	std::string path = Application::PATH_MODEL + "Player/";
	animComp_->Add((int)Player::ANIM_TYPE::IDLE, path + "Idle.mv1", 20.0f);
	animComp_->Add((int)Player::ANIM_TYPE::RUN, path + "Run.mv1", 20.0f);
	animComp_->Add((int)Player::ANIM_TYPE::FAST_RUN, path + "FastRun.mv1", 20.0f);
	animComp_->Add((int)Player::ANIM_TYPE::JUMP, path + "Jump.mv1", 60.0f);
	animComp_->Add((int)Player::ANIM_TYPE::WARP_PAUSE, path + "WarpPose.mv1", 60.0f);
	animComp_->Add((int)Player::ANIM_TYPE::FLY, path + "Flying.mv1", 60.0f);
	animComp_->Add((int)Player::ANIM_TYPE::FALLING, path + "Falling.mv1", 80.0f);
	animComp_->Add((int)Player::ANIM_TYPE::VICTORY, path + "Victory.mv1", 60.0f);

	animComp_->Play((int)Player::ANIM_TYPE::IDLE);
	currentAnimType_ = (int)Player::ANIM_TYPE::IDLE;
}

void RemotePlayer::Update(void)
{
	// 重力落下で地面の下に沈まないよう、アニメーションと描画行列のみ更新する
	if (animComp_)
	{
		animComp_->Update();
	}
	transform_.Update();
}

void RemotePlayer::Draw(void)
{
	CharactorBase::Draw();
}

void RemotePlayer::ApplyNetworkState(const VECTOR& pos, const VECTOR& rot, int animType)
{
	// 座標と向きを反映（Quaternion と オイラー角の両方を更新して確実に回転させる）
	transform_.pos = pos;
	transform_.rot = rot;
	transform_.quaRot = Quaternion::Euler(rot);

	// アニメーションが変わっていたら切り替え
	if (animComp_ && animType != currentAnimType_)
	{
		animComp_->Play(animType);
		currentAnimType_ = animType;
	}
}