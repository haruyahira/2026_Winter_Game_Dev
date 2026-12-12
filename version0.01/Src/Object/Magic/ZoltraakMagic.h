#pragma once
#include <DxLib.h>

#include "GenericMagic.h"

#include "Utility/AsoUtility.h"

class ZoltraakMagic : public GenericMagic
{
public:
    ZoltraakMagic(const MagicData& data);
    virtual ~ZoltraakMagic();

    void Init() override;
    void Update() override;
    void Draw() override;
    void Fire(const Transform& spawnTransform, VECTOR dir) override;

    // プレイヤー側の魔力切れ等で外部からビームを収束終了させる
    void ForceEnd(void);

    void SetRemoteTransform(const VECTOR& pos, const VECTOR& dir) {
        originPos_ = pos;
        fireDir_ = VNorm(dir);
    }

    VECTOR GetOriginPos(void) const { return originPos_; }
    VECTOR GetEndPos(void) const { return VAdd(originPos_, VScale(fireDir_, END_DISTANCE)); }

    bool CanHit(void) const override { return isAlive_ && (hitCooldown_ <= 0.0f); }
    void OnHit(void) override { hitCooldown_ = HIT_INTERVAL; }

private:
    const float SPAWN_DISTANCE = 850.0f;
    const float END_DISTANCE = 50000.0f;
    const float HIT_INTERVAL = 0.1f;

    void CreateProceduralTextures(void);
    void CreateProceduralSounds(void);
    void StopAllSounds(void);

    int coreTexHandle_;       // 中心の真っ白な光柱
    int darkFlameTexHandle_;  // うねる漆黒・黒紫の闇オーラ
    int edgeGlowTexHandle_;   // 芯を囲む高密度粒子＆白い稲妻
    int muzzleTexHandle_;     // 砲口の閃光＆放射スパーク
    int sparkleTexHandle_;    // グロー＆十字閃光スパークル

    int fireSeHandle_;        // 発射インパクト音（単発）
    int loopSeHandle_;        // 照射中の魔力奔流＆放電スパーク音（ループ）
    int endSeHandle_;         // 終了時の魔力収束音（単発）

    float currentTime_;
    float beamSpeed_;
    float syncTimer_ = 0.0f;
    float hitCooldown_ = 0.0f;
    VECTOR originPos_;
    VECTOR fireDir_;
};