#include "Player.h"

#include <string>

#include "Application.h"
#include "Manager/Camera.h"
#include "Manager/InputManager.h"
#include "Manager/ResourceManager.h"
#include "Manager/SceneManager.h"
#include "Object/Components/AnimationComponent.h"
#include "Object/Components/MagicCircleComponent.h"
#include "Object/Components/ModelRenderComponent.h"
#include "Object/Components/PlayerControlComponent.h"
#include "Object/Components/StaffComponent.h"
#include "Object/Magic/GenericMagic.h" 
#include "Object/Magic/MagicData.h" 

Player::Player(void)
    : controlComp_(nullptr)
    , isCasting_(false)
    , currentCastTime_(0.0f)
    , isAiming_(false)
    , isEventLocked_(false)
    , maxHp_(MAX_HP)
    , currentHp_(MAX_HP)
    , maxMana_(MAX_MANA)
    , currentMana_(MAX_MANA)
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
    animComp_->Add((int)ANIM_TYPE::IDLE, path + "Idle.mv1", ANIM_SPEED_GROUND);
    animComp_->Add((int)ANIM_TYPE::RUN, path + "Run.mv1", ANIM_SPEED_GROUND);
    animComp_->Add((int)ANIM_TYPE::FAST_RUN, path + "FastRun.mv1", ANIM_SPEED_GROUND);
    animComp_->Add((int)ANIM_TYPE::JUMP, path + "Jump.mv1", ANIM_SPEED_AIR);
    animComp_->Add((int)ANIM_TYPE::WARP_PAUSE, path + "WarpPose.mv1", ANIM_SPEED_AIR);
    animComp_->Add((int)ANIM_TYPE::FLY, path + "Flying.mv1", ANIM_SPEED_AIR);
    animComp_->Add((int)ANIM_TYPE::FALLING, path + "Falling.mv1", ANIM_SPEED_FALLING);
    animComp_->Add((int)ANIM_TYPE::VICTORY, path + "Victory.mv1", ANIM_SPEED_AIR);

    animComp_->Play((int)ANIM_TYPE::IDLE);
}

void Player::Update(void)
{
    auto& ins = InputManager::GetInstance();
    float dt = SceneManager::GetInstance().GetDeltaTime();

    // 死亡中 または イベント演出中は操作・詠唱・自然回復を行わない
    if (IsDead() || isEventLocked_)
    {
        isAiming_ = false;
        if (staffComp_)
        {
            staffComp_->SetAiming(false);
        }
        CharactorBase::Update();
        return;
    }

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

            // ゾルトラーク等の照射維持中は時間経過で魔力（不足時はHP）を消費する
            if (mData.manaDrainPerSec > 0.0f)
            {
                ConsumeMana(mData.manaDrainPerSec * dt);

                // HPまで尽きて死亡したらビーム・音・ネットワーク同期を強制終了
                if (IsDead())
                {
                    isCasting_ = false;
                    if (controlComp_)
                    {
                        controlComp_->StopActiveZoltraak();
                    }
                }
            }

            // フリーカメラ中はクリックしても魔法陣が消えないようにする
            if (isCasting_ && mainCamera.IsActive() && (currentCastTime_ - mData.castTime) > BEAM_CANCEL_GRACE_TIME &&
                (ins.IsTrgMouseLeft() || CheckHitKey(KEY_INPUT_RETURN) || ins.IsTrgDown(KEY_INPUT_TAB)))
            {
                isCasting_ = false;
                if (controlComp_)
                {
                    controlComp_->StopActiveZoltraak();
                }
            }
        }
    }
    else
    {
        // 詠唱・照射していない間は魔力を自然回復
        RecoverMana(MANA_REGEN_PER_SEC * dt);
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

    // ステータスゲージ描画（上段：HP / 下段：MP）
    unsigned int bgColor = GetColor(COLOR_BAR_BG[0], COLOR_BAR_BG[1], COLOR_BAR_BG[2]);
    unsigned int frameColor = GetColor(COLOR_BAR_FRAME[0], COLOR_BAR_FRAME[1], COLOR_BAR_FRAME[2]);
    unsigned int textNormalColor = GetColor(COLOR_TEXT_NORMAL[0], COLOR_TEXT_NORMAL[1], COLOR_TEXT_NORMAL[2]);

    // HPゲージ
    float hpRatio = (maxHp_ > 0.0f) ? (currentHp_ / maxHp_) : 0.0f;
    unsigned int hpColor = GetColor(COLOR_HP_HIGH[0], COLOR_HP_HIGH[1], COLOR_HP_HIGH[2]);
    if (hpRatio <= HP_RATIO_LOW)
    {
        hpColor = GetColor(COLOR_HP_LOW[0], COLOR_HP_LOW[1], COLOR_HP_LOW[2]);
    }
    else if (hpRatio <= HP_RATIO_MID)
    {
        hpColor = GetColor(COLOR_HP_MID[0], COLOR_HP_MID[1], COLOR_HP_MID[2]);
    }

    DrawBox(UI_BAR_X, UI_HP_BAR_Y, UI_BAR_X + UI_BAR_W, UI_HP_BAR_Y + UI_BAR_H, bgColor, TRUE);
    DrawBox(UI_BAR_X, UI_HP_BAR_Y, UI_BAR_X + static_cast<int>(UI_BAR_W * hpRatio), UI_HP_BAR_Y + UI_BAR_H, hpColor, TRUE);
    DrawBox(UI_BAR_X, UI_HP_BAR_Y, UI_BAR_X + UI_BAR_W, UI_HP_BAR_Y + UI_BAR_H, frameColor, FALSE);
    DrawFormatString(UI_BAR_X, UI_HP_BAR_Y + UI_TEXT_OFFSET_Y, textNormalColor, "HP: %.0f / %.0f", currentHp_, maxHp_);

    // MPゲージ
    float mpRatio = (maxMana_ > 0.0f) ? (currentMana_ / maxMana_) : 0.0f;
    unsigned int mpColor = GetColor(COLOR_MP_BAR[0], COLOR_MP_BAR[1], COLOR_MP_BAR[2]);

    DrawBox(UI_BAR_X, UI_MP_BAR_Y, UI_BAR_X + UI_BAR_W, UI_MP_BAR_Y + UI_BAR_H, bgColor, TRUE);
    DrawBox(UI_BAR_X, UI_MP_BAR_Y, UI_BAR_X + static_cast<int>(UI_BAR_W * mpRatio), UI_MP_BAR_Y + UI_BAR_H, mpColor, TRUE);
    DrawBox(UI_BAR_X, UI_MP_BAR_Y, UI_BAR_X + UI_BAR_W, UI_MP_BAR_Y + UI_BAR_H, frameColor, FALSE);

    if (currentMana_ <= 0.0f && !IsDead())
    {
        unsigned int warnColor = GetColor(COLOR_TEXT_WARN[0], COLOR_TEXT_WARN[1], COLOR_TEXT_WARN[2]);
        DrawFormatString(UI_BAR_X, UI_MP_BAR_Y + UI_TEXT_OFFSET_Y, warnColor, "MP: 0 / %.0f (HP消費中)", maxMana_);
    }
    else
    {
        DrawFormatString(UI_BAR_X, UI_MP_BAR_Y + UI_TEXT_OFFSET_Y, textNormalColor, "MP: %.0f / %.0f", currentMana_, maxMana_);
    }
}

void Player::StartCasting(const std::string& spellName)
{
    if (IsDead() || isEventLocked_) return;
    if (!MagicDatabase::IsValidSpell(spellName)) return;

    MagicData mData = MagicDatabase::GetData(spellName);

    // MPを消費（不足分はHPから消費し、HPが0になるまで発動可能）
    if (!ConsumeMana(mData.manaCost))
    {
        return;
    }

    isCasting_ = true;
    currentCastTime_ = 0.0f;
    castingSpell_ = spellName;
}

void Player::SetEventLocked(bool locked)
{
    isEventLocked_ = locked;
    if (locked)
    {
        isAiming_ = false;
        isCasting_ = false;
        if (controlComp_)
        {
            controlComp_->StopActiveZoltraak();
        }
    }
}

void Player::Damage(float amount)
{
    if (amount <= 0.0f || IsDead()) return;

    currentHp_ -= amount;
    if (currentHp_ <= 0.0f)
    {
        currentHp_ = 0.0f;
        isCasting_ = false;
        isAiming_ = false;
        if (controlComp_)
        {
            controlComp_->StopActiveZoltraak();
        }
    }
}

void Player::Heal(float amount)
{
    if (amount <= 0.0f || IsDead()) return;

    currentHp_ += amount;
    if (currentHp_ > maxHp_)
    {
        currentHp_ = maxHp_;
    }
}

bool Player::ConsumeMana(float amount)
{
    if (IsDead())
    {
        return false;
    }

    if (currentMana_ >= amount)
    {
        currentMana_ -= amount;
        return true;
    }

    // 魔力が足りない場合は残りのMPをすべて使い切り、不足分をHPから消費する
    float deficit = amount - currentMana_;
    currentMana_ = 0.0f;
    Damage(deficit);

    // 生きている状態から消費した最後の一撃（HPが0になった瞬間）までは発動させる
    return true;
}

void Player::RecoverMana(float amount)
{
    if (IsDead()) return;

    currentMana_ += amount;
    if (currentMana_ > maxMana_)
    {
        currentMana_ = maxMana_;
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

void Player::SetPos(const VECTOR& pos)
{
    transform_.pos = pos;
    transform_.Update();
}