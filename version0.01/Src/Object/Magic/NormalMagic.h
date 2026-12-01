#pragma once
#include <memory>
#include <DxLib.h>
#include "GenericMagic.h"
#include "../../Utility/AsoUtility.h"

class MagicCircleComponent;

struct NormalBeamParamCBuffer
{
    float time;
    float beamSpeed;
    float dummy[2];
    FLOAT4 auraColor;
};

class NormalMagic : public GenericMagic
{
public:
    static constexpr float END_DISTANCE = 50000.0f; // ビームの最大射程
    static constexpr float DURATION = 0.25f;        // ビームが出てから消えるまでの時間（秒）

    NormalMagic(const MagicData& data);
    virtual ~NormalMagic();

    void Init() override;
    void Update() override;
    void Draw() override;
    void Fire(const Transform& spawnTransform, VECTOR dir) override;

    // 線分判定用のビーム始点（根元）と終点（先端）を取得
    VECTOR GetOriginPos(void) const { return originPos_; }
    VECTOR GetEndPos(void) const { return VAdd(originPos_, VScale(fireDir_, END_DISTANCE)); }

    // 単発ビーム用のヒット判定制御（1回当たったら判定だけオフにし、見た目は残す）
    bool CanHit(void) const override { return isAlive_ && !hasHit_; }
    void OnHit(void) override { hasHit_ = true; }

private:
    void DrawBeamLayer(VECTOR pos, VECTOR scale, FLOAT4 color, int blendMode, int blendParam);

    int pixelShaderHandle_;
    int noiseTextureHandle_;
    int cbufferHandle_;

    float currentTime_;
    float beamSpeed_;
    bool hasHit_;              // すでに敵にヒットしたかどうか
    VECTOR originPos_;         // 発射基点（ビームの根元）
    VECTOR fireDir_;           // 発射方向

    float circleSize_;         // 魔法陣のサイズ（MagicDataからコピー）
    unsigned int circleColor_; // 魔法陣の色（MagicDataからコピー）

    std::unique_ptr<MagicCircleComponent> magicCircleComp_; // 発射時の魔法陣描画用
};