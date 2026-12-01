#include "Player.h"
#include <string>
#include "../../../Application.h"
#include "../../../Manager/Camera.h"
#include "../../../Manager/InputManager.h"
#include "../../../Manager/ResourceManager.h"
#include "../../../Manager/SceneManager.h"
#include "../../Components/AnimationComponent.h"
#include "../../Components/MagicCircleComponent.h"
#include "../../Components/ModelRenderComponent.h"
#include "../../Components/PlayerControlComponent.h"
#include "../../Components/StaffComponent.h"
#include "../../Magic/GenericMagic.h" 
#include "../../Magic/MagicData.h" 

Player::Player(void)
    : controlComp_(nullptr)
    , isCasting_(false)
    , currentCastTime_(0.0f)
    , isAiming_(false)
{
}

Player::~Player(void)
{
}

void Player::InitDetail(void)
{
    LoadAndSetupModel(ResourceManager::SRC::PLAYER, INIT_SCALE, INIT_POSITION, INIT_AXIS);
    SetupCapsule(CAPSULE_TOP, CAPSULE_BOTTOM, CAPSULE_RADIUS);
    InitAnimation();

    // プレイヤー操作コンポーネントの登録
    controlComp_ = std::make_shared<PlayerControlComponent>();
    if (spawnActorFunc_)
    {
        controlComp_->SetSpawnFunc(spawnActorFunc_);
    }
    AddComponent(controlComp_);

    // 魔法陣描画コンポーネントの初期化
    magicCircleComp_ = std::make_shared<MagicCircleComponent>();
    magicCircleComp_->Init();

    // 魔法武器（杖）コンポーネントの初期化・登録
    staffComp_ = std::make_shared<StaffComponent>();
    staffComp_->Init();
    AddComponent(staffComp_);

    // 一人称視点のためプレイヤー本体モデルは非表示にする
    if (modelRenderComp_)
    {
        modelRenderComp_->SetActive(false);
    }
}

void Player::InitAnimation(void)
{
    if (!animComp_) return;
    std::string path = Application::PATH_MODEL + "Player/";
    animComp_->Add((int)ANIM_TYPE::IDLE, path + "Idle.mv1", 20.0f);
    animComp_->Add((int)ANIM_TYPE::RUN, path + "Run.mv1", 20.0f);
    animComp_->Add((int)ANIM_TYPE::FAST_RUN, path + "FastRun.mv1", 20.0f);
    animComp_->Add((int)ANIM_TYPE::JUMP, path + "Jump.mv1", 60.0f);
    animComp_->Add((int)ANIM_TYPE::WARP_PAUSE, path + "WarpPose.mv1", 60.0f);
    animComp_->Add((int)ANIM_TYPE::FLY, path + "Flying.mv1", 60.0f);
    animComp_->Add((int)ANIM_TYPE::FALLING, path + "Falling.mv1", 80.0f);
    animComp_->Add((int)ANIM_TYPE::VICTORY, path + "Victory.mv1", 60.0f);

    animComp_->Play((int)ANIM_TYPE::IDLE);
}

void Player::Update(void)
{
    auto& ins = InputManager::GetInstance();

    // Tabキーを押したら構えを解除する
    if (ins.IsTrgDown(KEY_INPUT_TAB))
    {
        isAiming_ = false;
    }

    // 右クリックで構え状態のON/OFF切り替え（フリーカメラ中は無効）
    if (mainCamera.IsActive() && ins.IsTrgMouseRight())
    {
        isAiming_ = !isAiming_;
    }

    if (staffComp_)
    {
        // 狙い切り替え中なら構える
        staffComp_->SetAiming(isAiming_);
    }

    CharactorBase::Update();

    // 詠唱中の進行管理
    if (isCasting_)
    {
        MagicData mData = MagicDatabase::GetData(castingSpell_);
        float dt = SceneManager::GetInstance().GetDeltaTime();

        if (currentCastTime_ < mData.castTime)
        {
            currentCastTime_ += dt;
            if (currentCastTime_ >= mData.castTime)
            {
                if (controlComp_) controlComp_->ProcessMagic(castingSpell_);
                // ゾルトラーク以外の単発魔法は発動と同時に詠唱魔法陣を閉じる
                if (mData.name != "zoltraak") isCasting_ = false;
            }
        }
        else
        {
            currentCastTime_ += dt;

            // フリーカメラ中はクリックしても魔法陣が消えないようにする
            if (mainCamera.IsActive() && (currentCastTime_ - mData.castTime) > 0.3f &&
                (ins.IsTrgMouseLeft() || CheckHitKey(KEY_INPUT_RETURN) || ins.IsTrgDown(KEY_INPUT_TAB)))
            {
                isCasting_ = false;
            }
        }
    }
}

void Player::Draw()
{
    CharactorBase::Draw();

    // 通常の詠唱時の魔法陣
    if (isCasting_ && magicCircleComp_)
    {
        magicCircleComp_->DrawSpell(castingSpell_, currentCastTime_);
    }

    // 飛行中なら足元に魔法陣を描画
    if (controlComp_ && controlComp_->GetState() == PlayerControlComponent::STATE::FLY && magicCircleComp_)
    {
        magicCircleComp_->DrawAtFeet(transform_.pos, controlComp_->GetFlyTime());
    }
}

void Player::StartCasting(const std::string& spellName)
{
    if (MagicDatabase::IsValidSpell(spellName))
    {
        isCasting_ = true;
        currentCastTime_ = 0.0f;
        castingSpell_ = spellName;
    }
}

void Player::SetSpawnFunc(std::function<void(std::unique_ptr<ActorBase>)> func)
{
    spawnActorFunc_ = func;
    if (controlComp_) controlComp_->SetSpawnFunc(func);
}

void Player::OnLanding(void)
{
    if (controlComp_) controlComp_->OnLanding();
}

int Player::GetCurrentAnimType(void) const
{
    return animComp_ ? animComp_->GetPlayType() : 0;
}

bool Player::IsFastFlying(void) const
{
    return controlComp_ ? controlComp_->IsFastFlying() : false;
}