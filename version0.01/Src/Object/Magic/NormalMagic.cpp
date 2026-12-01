#include <cmath>
#include <algorithm>
#include "NormalMagic.h"
#include "../../Manager/SceneManager.h"
#include "../../Utility/AsoUtility.h"
#include "../Components/MagicCircleComponent.h"
#include "../Components/ProjectileComponent.h"

NormalMagic::NormalMagic(const MagicData& data)
    : GenericMagic(data)
    , pixelShaderHandle_(-1)
    , noiseTextureHandle_(-1)
    , cbufferHandle_(-1)
    , currentTime_(0.0f)
    , beamSpeed_(6.0f)
    , hasHit_(false)
    , originPos_(VGet(0.0f, 0.0f, 0.0f))
    , fireDir_(VGet(0.0f, 0.0f, 1.0f))
    , circleSize_(data.circleSize)
    , circleColor_(data.circleColor)
    , magicCircleComp_(nullptr)
{
}

NormalMagic::~NormalMagic()
{
    if (pixelShaderHandle_ != -1) DeleteShader(pixelShaderHandle_);
    if (noiseTextureHandle_ != -1) DeleteGraph(noiseTextureHandle_);
    if (cbufferHandle_ != -1) DeleteShaderConstantBuffer(cbufferHandle_);
}

void NormalMagic::Init()
{
    GenericMagic::Init();
    collisionRadius_ = 90.0f;

    // 単発ビームの寿命と当たり判定は自前で制御するためProjectileComponentは無効化
    if (projectileComp_)
    {
        projectileComp_->SetActive(false);
        projectileComp_->SetOnExpire(nullptr);
    }

    // 発射時に展開する魔法陣コンポーネントの生成・初期化
    magicCircleComp_ = std::make_unique<MagicCircleComponent>();
    magicCircleComp_->Init();
}

void NormalMagic::Fire(const Transform& spawnTransform, VECTOR dir)
{
    GenericMagic::Fire(spawnTransform, dir);

    if (projectileComp_)
    {
        projectileComp_->SetActive(false);
    }

    originPos_ = spawnTransform.pos;

    // 飛行中の真上・真下撃ちで LookRotation が NaN になるのを防ぐ
    VECTOR safeDir = (VSquareSize(dir) > 0.0001f) ? VNorm(dir) : VGet(0.0f, 0.0f, 1.0f);
    if (std::abs(safeDir.y) > 0.995f)
    {
        safeDir.y = (safeDir.y > 0.0f) ? 0.995f : -0.995f;
        safeDir = VNorm(safeDir);
    }
    fireDir_ = safeDir;

    transform_.pos = originPos_;
    transform_.quaRot = Quaternion::LookRotation(fireDir_);
    currentTime_ = 0.0f;
    hasHit_ = false;
}

void NormalMagic::Update()
{
    bool wasAlive = isAlive_;
    GenericMagic::Update();

    if (wasAlive)
    {
        isAlive_ = true;
    }

    if (isAlive_)
    {
        float dt = SceneManager::GetInstance().GetDeltaTime();
        currentTime_ += dt;

        if (currentTime_ >= DURATION)
        {
            Destroy();
            return;
        }

        transform_.pos = originPos_;
        transform_.quaRot = Quaternion::LookRotation(fireDir_);
    }
}

void NormalMagic::DrawBeamLayer(VECTOR pos, VECTOR scale, FLOAT4 color, int blendMode, int blendParam)
{
    if (transform_.modelId == -1) return;

    VECTOR localOffset = VGet(0.0f, -20.5f, 0.0f);
    MATRIX matOffset = MGetTranslate(localOffset);

    MATRIX matScl = MGetScale(scale);
    MATRIX matRot = transform_.quaRot.GetMatrix();
    MATRIX matPos = MGetTranslate(pos);

    // 順番は「ズレ補正」→「拡大」→「回転」→「移動」
    MATRIX matWorld = MMult(matOffset, matScl);
    matWorld = MMult(matWorld, matRot);
    matWorld = MMult(matWorld, matPos);

    MV1SetMatrix(transform_.modelId, matWorld);

    // シェーダーを使わず標準3Dモデルパイプラインのみで描画
    MV1SetUseOrigShader(FALSE);
    SetUseVertexShader(-1);
    SetUsePixelShader(-1);

    COLOR_F colF = GetColorF(color.x, color.y, color.z, color.w);
    MV1SetDifColorScale(transform_.modelId, colF);
    MV1SetEmiColorScale(transform_.modelId, colF);

    SetDrawBlendMode(blendMode, blendParam);
    MV1DrawModel(transform_.modelId);
}

void NormalMagic::Draw()
{
    if (!isAlive_)
    {
        GenericMagic::Draw();
        return;
    }

    // 他の描画のステートをリセットして標準MV1DrawModelを確実に有効化
    RefreshDxLibDirect3DSetting();

    float lifeRate = currentTime_ / DURATION;
    if (lifeRate > 1.0f) lifeRate = 1.0f;
    float remainRate = 1.0f - lifeRate;

    // 中盤までしっかり太さを保ち、最後にスッと細く消えるカーブ
    float burst = (lifeRate < 0.12f) ? (0.65f + 0.35f * (lifeRate / 0.12f)) : 1.0f;
    float widthScale = burst * std::pow(remainRate, 0.45f);
    float alphaCurve = std::pow(remainRate, 0.55f);

    // 発射の瞬間に手前から奥へ一気に伸びるZスケール
    float stretchZ = 100.0f * (std::min)(1.0f, lifeRate * 12.0f + 0.25f);

    int fadeAlpha = static_cast<int>(160.0f * alphaCurve);
    int fadeAdd = static_cast<int>(255.0f * alphaCurve);

    SetUseLighting(FALSE);
    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(FALSE);
    MV1SetUseZBuffer(transform_.modelId, TRUE);
    MV1SetWriteZBuffer(transform_.modelId, FALSE);
    SetUseBackCulling(FALSE);

    // 第1層：周囲を囲う黒紫のαオーラ（正面視でも輪郭が浮かび上がるように強調）
    DrawBeamLayer(
        originPos_,
        VGet(7.0f * widthScale, 7.0f * widthScale, stretchZ),
        { 0.12f, 0.08f, 0.28f, 0.6f * alphaCurve },
        DX_BLENDMODE_ALPHA, fadeAlpha
    );

    // 第2層：中間の淡い氷青発光オーラ
    DrawBeamLayer(
        originPos_,
        VGet(5.1f * widthScale, 5.1f * widthScale, stretchZ),
        { 0.85f, 0.95f, 1.0f, 0.75f * alphaCurve },
        DX_BLENDMODE_ADD, fadeAdd
    );

    // 第3層：内側の高輝度発光オーラ
    DrawBeamLayer(
        originPos_,
        VGet(3.7f * widthScale, 3.7f * widthScale, stretchZ),
        { 2.0f, 2.0f, 2.0f, 0.88f * alphaCurve },
        DX_BLENDMODE_ADD, fadeAdd
    );

    // 一番内側：純白の芯
    DrawBeamLayer(
        originPos_,
        VGet(2.4f * widthScale, 2.4f * widthScale, stretchZ),
        { 3.0f, 3.0f, 3.0f, 1.0f * alphaCurve },
        DX_BLENDMODE_ADD, fadeAdd
    );

    // 他の描画に影響しないようカラースケールとステートを復元
    MV1SetDifColorScale(transform_.modelId, GetColorF(1.0f, 1.0f, 1.0f, 1.0f));
    MV1SetEmiColorScale(transform_.modelId, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
    MV1SetWriteZBuffer(transform_.modelId, TRUE);
    SetUseBackCulling(TRUE);

    // 真正面から見ても奥へ飛んでいる軌道が分かるよう、ビーム周囲を奥へ走る光のストリークを描画
    {
        VECTOR refUp = (std::abs(fireDir_.y) > 0.95f) ? VGet(1.0f, 0.0f, 0.0f) : VGet(0.0f, 1.0f, 0.0f);
        VECTOR rightVec = VNorm(VCross(refUp, fireDir_));
        VECTOR upVec = VNorm(VCross(fireDir_, rightVec));

        SetDrawBlendMode(DX_BLENDMODE_ADD, fadeAdd);
        const int STREAK_COUNT = 18;
        for (int i = 0; i < STREAK_COUNT; ++i)
        {
            float angle = (static_cast<float>(i) / STREAK_COUNT) * 6.2831853f + currentTime_ * 6.0f;
            float phase = std::fmod(lifeRate * 2.5f + static_cast<float>(i) / STREAK_COUNT, 1.0f);

            float distStart = 80.0f + phase * 6500.0f;
            float distEnd = distStart + 500.0f;
            float rad = (55.0f + (i % 3) * 22.0f) * widthScale;

            VECTOR radial = VAdd(VScale(rightVec, std::cos(angle)), VScale(upVec, std::sin(angle)));
            VECTOR p0 = VAdd(VAdd(originPos_, VScale(fireDir_, distStart)), VScale(radial, rad));
            VECTOR p1 = VAdd(VAdd(originPos_, VScale(fireDir_, distEnd)), VScale(radial, rad * 0.85f));

            DrawLine3D(p0, p1, GetColor(210, 240, 255));
        }
    }

    SetWriteZBuffer3D(TRUE);
    SetUseLighting(TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 255);

    // 発射直後の短時間（0.20秒）だけ魔法陣を展開し、その後は消してビームを見やすくする
    const float CIRCLE_DURATION = 0.20f;
    if (magicCircleComp_ && currentTime_ < CIRCLE_DURATION)
    {
        float circleRate = currentTime_ / CIRCLE_DURATION;
        float shrink = (circleRate > 0.7f)
            ? (1.0f - (circleRate - 0.7f) / 0.3f)
            : 1.0f;

        float baseSize = (circleSize_ > 0.0f) ? circleSize_ * 0.35f : 140.0f;
        float size = baseSize * shrink;
        VECTOR circlePos = VSub(originPos_, VScale(fireDir_, 10.0f));

        magicCircleComp_->DrawAtPosition(
            circlePos,
            fireDir_,
            currentTime_,
            size,
            circleColor_
        );
    }

#ifdef _DEBUG
    SetUseZBuffer3D(FALSE);
    SetWriteZBuffer3D(FALSE);

    VECTOR startPos = GetOriginPos();
    VECTOR endPos = GetEndPos();

    DrawLine3D(startPos, endPos, GetColor(0, 255, 0));
    DrawCapsule3D(
        startPos,
        endPos,
        collisionRadius_,
        16,
        GetColor(255, 0, 0),
        GetColor(255, 255, 255),
        FALSE
    );

    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(TRUE);
    SetUseLighting(TRUE);
#endif
}