#include <cmath>
#include <cstring>
#include <cstdint>
#include <vector>
#include <algorithm>
#include "ZoltraakMagic.h"
#include "../../Manager/SceneManager.h"
#include "../../Manager/InputManager.h"
#include "../../Manager/Camera.h"
#include "../../Manager/NetworkManager.h"
#include "../../Utility/AsoUtility.h"
#include "../Components/ProjectileComponent.h"

namespace
{
    // float波形(-1.0f〜1.0f)をメモリ上のWAVデータに変換してDXライブラリに読み込む
    int CreateSoundFromFloatBuffer(const std::vector<float>& samples, int sampleRate)
    {
        uint32_t numSamples = static_cast<uint32_t>(samples.size());
        uint32_t dataBytes = numSamples * sizeof(int16_t);
        uint32_t fileSize = 36 + dataBytes;

        std::vector<uint8_t> wav(44 + dataBytes);
        auto writeU32 = [&](size_t offset, uint32_t v)
            {
                wav[offset + 0] = static_cast<uint8_t>(v & 0xFF);
                wav[offset + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
                wav[offset + 2] = static_cast<uint8_t>((v >> 16) & 0xFF);
                wav[offset + 3] = static_cast<uint8_t>((v >> 24) & 0xFF);
            };
        auto writeU16 = [&](size_t offset, uint16_t v)
            {
                wav[offset + 0] = static_cast<uint8_t>(v & 0xFF);
                wav[offset + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
            };

        std::memcpy(&wav[0], "RIFF", 4);
        writeU32(4, fileSize);
        std::memcpy(&wav[8], "WAVE", 4);
        std::memcpy(&wav[12], "fmt ", 4);
        writeU32(16, 16);
        writeU16(20, 1); // PCM
        writeU16(22, 1); // モノラル
        writeU32(24, sampleRate);
        writeU32(28, sampleRate * 2);
        writeU16(32, 2);
        writeU16(34, 16);
        std::memcpy(&wav[36], "data", 4);
        writeU32(40, dataBytes);

        int16_t* pcm = reinterpret_cast<int16_t*>(&wav[44]);
        for (uint32_t i = 0; i < numSamples; ++i)
        {
            float clamped = (std::max)(-1.0f, (std::min)(1.0f, samples[i]));
            pcm[i] = static_cast<int16_t>(clamped * 32767.0f);
        }

        return LoadSoundMemByMemImage(wav.data(), static_cast<int>(wav.size()));
    }
}

ZoltraakMagic::ZoltraakMagic(const MagicData& data)
    : GenericMagic(data)
    , coreTexHandle_(-1)
    , darkFlameTexHandle_(-1)
    , edgeGlowTexHandle_(-1)
    , muzzleTexHandle_(-1)
    , sparkleTexHandle_(-1)
    , fireSeHandle_(-1)
    , loopSeHandle_(-1)
    , endSeHandle_(-1)
    , currentTime_(0.0f)
    , beamSpeed_(4.8f)
    , syncTimer_(0.0f)
    , hitCooldown_(0.0f)
    , originPos_(VGet(0.0f, 0.0f, 0.0f))
    , fireDir_(VGet(0.0f, 0.0f, 1.0f))
{
}

ZoltraakMagic::~ZoltraakMagic()
{
    StopAllSounds();

    if (coreTexHandle_ != -1) DeleteGraph(coreTexHandle_);
    if (darkFlameTexHandle_ != -1) DeleteGraph(darkFlameTexHandle_);
    if (edgeGlowTexHandle_ != -1) DeleteGraph(edgeGlowTexHandle_);
    if (muzzleTexHandle_ != -1) DeleteGraph(muzzleTexHandle_);
    if (sparkleTexHandle_ != -1) DeleteGraph(sparkleTexHandle_);

    if (fireSeHandle_ != -1) DeleteSoundMem(fireSeHandle_);
    if (loopSeHandle_ != -1) DeleteSoundMem(loopSeHandle_);
    if (endSeHandle_ != -1) DeleteSoundMem(endSeHandle_);
}

void ZoltraakMagic::StopAllSounds(void)
{
    if (fireSeHandle_ != -1 && CheckSoundMem(fireSeHandle_) == 1)
    {
        StopSoundMem(fireSeHandle_);
    }
    if (loopSeHandle_ != -1 && CheckSoundMem(loopSeHandle_) == 1)
    {
        StopSoundMem(loopSeHandle_);
    }
}

void ZoltraakMagic::CreateProceduralSounds(void)
{
    const int SAMPLE_RATE = 44100;
    uint32_t seed = 20261128u;
    auto randFloat = [&]() -> float
        {
            seed = seed * 1664525u + 1013904223u;
            return (static_cast<float>(seed & 0xFFFF) / 32767.5f) - 1.0f;
        };

    // ---------------------------------------------------------
    // 1. 発射インパクト音（0.95秒：鋭い空気圧縮アタック＋重低音パンチ＋初期プラズマ爆発）
    // ---------------------------------------------------------
    {
        const float DURATION_SEC = 0.95f;
        int totalSamples = static_cast<int>(SAMPLE_RATE * DURATION_SEC);
        std::vector<float> buf(totalSamples, 0.0f);

        float phaseSub = 0.0f;
        float phasePunch = 0.0f;
        float phaseRattle = 0.0f;
        float lpBlast = 0.0f;
        float prevN = 0.0f;

        for (int i = 0; i < totalSamples; ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float attack = (t < 0.003f) ? (t / 0.003f) : 1.0f;

            // (A) 発射瞬間の鋭い空気圧縮・空間断裂音（「バシュッ！」）
            float n = randFloat();
            float hpCrack = n - prevN;
            prevN = n;
            float snapBurst = hpCrack * std::exp(-t * 28.0f) * 0.95f;

            // (B) 125Hz -> 28Hz へ一気に落ちる重低音ショックウェーブ（「ドォン！」）
            float freqSub = 28.0f + 97.0f * std::exp(-t * 19.0f);
            phaseSub += (6.2831853f * freqSub) / SAMPLE_RATE;
            float subBoom = std::sin(phaseSub) * std::exp(-t * 2.8f) * 1.05f;

            // (C) 中低域の太い打撃ボディ（240Hz -> 55Hz）
            float freqPunch = 55.0f + 185.0f * std::exp(-t * 15.0f);
            phasePunch += (6.2831853f * freqPunch) / SAMPLE_RATE;
            float midPunch = std::tanh(std::sin(phasePunch) * 2.8f) * std::exp(-t * 4.5f) * 0.55f;

            // (D) 発射直後から始まる荒々しいプラズマ振動（「バリバリッ！」）
            phaseRattle += (6.2831853f * 42.0f) / SAMPLE_RATE;
            float rattlePulse = (std::sin(phaseRattle) > 0.0f) ? 1.0f : -0.65f;
            float initialPlasma = rattlePulse * (0.4f + 0.6f * std::abs(n)) * std::exp(-t * 3.2f) * 0.45f;

            // (E) 重厚な爆風ノイズ
            lpBlast += 0.14f * (n - lpBlast);
            float blast = lpBlast * std::exp(-t * 4.8f) * 0.85f;

            float mix = (snapBurst + subBoom + midPunch + initialPlasma + blast) * attack;
            buf[i] = std::tanh(mix * 1.6f) * 0.96f;
        }

        fireSeHandle_ = CreateSoundFromFloatBuffer(buf, SAMPLE_RATE);
        if (fireSeHandle_ != -1) ChangeVolumeSoundMem(255, fireSeHandle_);
    }

    // ---------------------------------------------------------
    // 2. 照射中のシームレスループ音（2.0秒周期：動画特有の「バリバリ・ガガガッ」プラズマ振動＋重低音奔流）
    // ---------------------------------------------------------
    {
        const float LOOP_SEC = 2.0f;
        int totalSamples = static_cast<int>(SAMPLE_RATE * LOOP_SEC);
        std::vector<float> buf(totalSamples, 0.0f);

        // ループ端で完全に繋がる整数周期の周波数
        const float fSub = 28.0f;  // 56周期（腹に響く超重低音）
        const float fBase = 42.0f;  // 84周期（バリバリ震えるプラズマ基音）
        const float fGrind = 84.0f;  // 168周期（荒々しい倍音）
        const float fChopper = 34.0f;  // 68周期（動画特有の「ガガガ・バリバリ」という高速脈動変調）

        float lpSub = 0.0f;
        float lpBody = 0.0f;
        float prevNoise = 0.0f;
        float sparkBurstEnv = 0.0f;

        for (int i = 0; i < totalSamples; ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float loopPhase = (t / LOOP_SEC) * 6.2831853f;
            float n = randFloat();

            // (A) 重厚なサブベース＋低域の轟音（「ズゥゥゥン・ゴォォォ」）
            float subWave = std::sin(6.2831853f * fSub * t);
            lpSub += 0.05f * (n - lpSub);
            float heavyBottom = (subWave * 0.72f + lpSub * 1.35f) * (0.88f + 0.12f * std::sin(loopPhase * 3.0f));

            // (B) 動画の要となる「バリバリバリッ！」という荒々しいプラズマパルス振動
            float saw = std::fmod(t * fBase, 1.0f) * 2.0f - 1.0f;
            float sqr = (std::sin(6.2831853f * fGrind * t) >= 0.0f) ? 1.0f : -1.0f;
            // 34Hzの高速チョッパー変調＋ランダムな荒れを加えて「バリバリ感」を作る
            float chop = 0.45f + 0.55f * (std::max)(0.0f, std::sin(6.2831853f * fChopper * t));
            float rawGrind = (saw * 0.55f + sqr * 0.45f) * chop * (0.75f + 0.25f * std::abs(n));
            lpBody += 0.22f * (rawGrind - lpBody); // 中低域の荒い粒立ちを残すカットオフ
            float plasmaGrind = std::tanh(lpBody * 2.6f) * 0.62f;

            // (C) 高密度の電気放電・火花スパーク（「バチバチ・シュワァァ」）
            float hpSpark = n - prevNoise;
            prevNoise = n;
            if (std::abs(n) > 0.955f)
            {
                sparkBurstEnv = 1.0f;
            }
            sparkBurstEnv *= 0.91f;
            float electricCrackle = hpSpark * (0.20f + sparkBurstEnv * 0.58f);

            float mix = heavyBottom + plasmaGrind + electricCrackle;
            buf[i] = std::tanh(mix * 1.45f) * 0.92f;
        }

        loopSeHandle_ = CreateSoundFromFloatBuffer(buf, SAMPLE_RATE);
        if (loopSeHandle_ != -1) ChangeVolumeSoundMem(240, loopSeHandle_);
    }

    // ---------------------------------------------------------
    // 3. 終了時の収束残響音（0.40秒：ビームが途切れた直後の低い残響）
    // ---------------------------------------------------------
    {
        const float END_SEC = 0.40f;
        int totalSamples = static_cast<int>(SAMPLE_RATE * END_SEC);
        std::vector<float> buf(totalSamples, 0.0f);

        float phaseDown = 0.0f;
        float lpTail = 0.0f;

        for (int i = 0; i < totalSamples; ++i)
        {
            float t = static_cast<float>(i) / SAMPLE_RATE;
            float env = std::pow(1.0f - (t / END_SEC), 2.2f);

            float freq = 65.0f * std::exp(-t * 6.5f) + 22.0f;
            phaseDown += (6.2831853f * freq) / SAMPLE_RATE;
            float tone = std::tanh(std::sin(phaseDown) * 1.8f) * 0.55f;

            float n = randFloat();
            lpTail += (0.09f * env + 0.02f) * (n - lpTail);

            buf[i] = std::tanh((tone + lpTail * 1.5f) * env * 1.3f) * 0.82f;
        }

        endSeHandle_ = CreateSoundFromFloatBuffer(buf, SAMPLE_RATE);
        if (endSeHandle_ != -1) ChangeVolumeSoundMem(215, endSeHandle_);
    }
}

void ZoltraakMagic::CreateProceduralTextures(void)
{
    const int W = 1024;
    const int H = 512;

    auto hash21 = [](float x, float y) -> float
        {
            float h = std::sin(x * 127.1f + y * 311.7f) * 43758.5453123f;
            return h - std::floor(h);
        };

    // ---------------------------------------------------------
    // 1. 中心コア用テクスチャ（くっきりした純白・淡い氷青色の光柱）
    // ---------------------------------------------------------
    int coreSoft = MakeARGB8ColorSoftImage(64, H);
    if (coreSoft != -1)
    {
        for (int y = 0; y < H; ++y)
        {
            float v = (static_cast<float>(y) / (H - 1)) * 2.0f - 1.0f;
            float dist = std::abs(v);
            float alphaF = (dist < 0.42f)
                ? 1.0f
                : std::pow((std::max)(0.0f, 1.0f - (dist - 0.42f) / 0.58f), 2.6f);
            int a = static_cast<int>(alphaF * 255.0f);
            for (int x = 0; x < 64; ++x)
            {
                DrawPixelSoftImage(coreSoft, x, y, 245, 252, 255, a);
            }
        }
        coreTexHandle_ = CreateGraphFromSoftImage(coreSoft);
        DeleteSoftImage(coreSoft);
    }

    // ---------------------------------------------------------
    // 2. 外側の黒紫オーラ ＆ 3. 芯を囲む「びっしりした白粒子＋稲妻」
    // ---------------------------------------------------------
    int darkSoft = MakeARGB8ColorSoftImage(W, H);
    int edgeSoft = MakeARGB8ColorSoftImage(W, H);
    if (darkSoft != -1 && edgeSoft != -1)
    {
        for (int x = 0; x < W; ++x)
        {
            float u = (static_cast<float>(x) / W) * 6.2831853f;

            float waveTop = 0.08f * std::sin(u * 3.0f + 0.3f) + 0.05f * std::cos(u * 7.0f - 1.1f);
            float waveBot = 0.08f * std::cos(u * 3.0f - 0.5f) + 0.05f * std::sin(u * 7.0f + 1.8f);

            float boundTop = 0.68f + waveTop;
            float boundBot = 0.68f + waveBot;

            float boltTrack1 = 0.46f + 0.11f * std::sin(u * 5.0f + 0.4f) + 0.05f * std::sin(u * 13.0f);
            float boltTrack2 = 0.48f + 0.10f * std::cos(u * 6.0f - 0.9f) + 0.05f * std::cos(u * 17.0f);

            for (int y = 0; y < H; ++y)
            {
                float v = (static_cast<float>(y) / (H - 1)) * 2.0f - 1.0f;
                float dist = std::abs(v);
                float bound = (v < 0.0f) ? boundTop : boundBot;

                float cloud = 0.5f + 0.5f * std::sin(u * 8.0f + v * 12.0f) * std::cos(u * 11.0f - v * 9.0f);
                float darkAlpha = 0.0f;
                if (dist < bound + 0.16f)
                {
                    float outerFade = 1.0f - (std::max)(0.0f, (dist - (bound - 0.12f)) / 0.28f);
                    darkAlpha = std::pow((std::max)(0.0f, outerFade), 1.6f) * (0.78f + 0.22f * cloud);
                    if (dist < 0.28f) darkAlpha *= (dist / 0.28f);
                }
                int da = static_cast<int>((std::min)(1.0f, (std::max)(0.0f, darkAlpha)) * 255.0f);
                DrawPixelSoftImage(darkSoft, x, y, 16, 11, 34, da);

                float gx = std::floor(x * 0.5f);
                float gy = std::floor(y * 0.5f);
                float rnd1 = hash21(gx, gy);
                float rnd2 = hash21(gx + 137.0f, gy + 251.0f);

                float zoneMask = 0.0f;
                if (dist >= 0.28f && dist <= 0.72f)
                {
                    float normZ = (dist - 0.28f) / 0.44f;
                    zoneMask = std::sin(normZ * 3.14159265f);
                }

                float fineSpark = (rnd1 > (0.48f - zoneMask * 0.26f)) ? std::pow((rnd1 - 0.22f) / 0.78f, 1.5f) : 0.0f;
                float brightDot = (rnd2 > (0.82f - zoneMask * 0.18f)) ? 1.35f : 0.0f;
                float particleGrain = (fineSpark * 0.95f + brightDot) * zoneMask;

                float dBolt1 = std::abs(dist - boltTrack1);
                float dBolt2 = std::abs(dist - boltTrack2);
                float lightning1 = (dBolt1 < 0.022f) ? std::pow(1.0f - (dBolt1 / 0.022f), 2.2f) * 1.3f : 0.0f;
                float lightning2 = (dBolt2 < 0.018f) ? std::pow(1.0f - (dBolt2 / 0.018f), 2.2f) * 1.1f : 0.0f;

                float edgeAlpha = particleGrain + lightning1 + lightning2;
                int ea = static_cast<int>((std::min)(1.0f, (std::max)(0.0f, edgeAlpha)) * 255.0f);
                DrawPixelSoftImage(edgeSoft, x, y, 225, 245, 255, ea);
            }
        }
        darkFlameTexHandle_ = CreateGraphFromSoftImage(darkSoft);
        edgeGlowTexHandle_ = CreateGraphFromSoftImage(edgeSoft);
        DeleteSoftImage(darkSoft);
        DeleteSoftImage(edgeSoft);
    }

    // ---------------------------------------------------------
    // 4. 砲口用テクスチャ
    // ---------------------------------------------------------
    const int MSIZE = 256;
    int muzzleSoft = MakeARGB8ColorSoftImage(MSIZE, MSIZE);
    if (muzzleSoft != -1)
    {
        float half = (MSIZE - 1) * 0.5f;
        for (int y = 0; y < MSIZE; ++y)
        {
            float ny = (y - half) / half;
            for (int x = 0; x < MSIZE; ++x)
            {
                float nx = (x - half) / half;
                float r = std::hypot(nx, ny);
                if (r >= 1.0f)
                {
                    DrawPixelSoftImage(muzzleSoft, x, y, 255, 255, 255, 0);
                    continue;
                }

                float angle = std::atan2(ny, nx);
                float coreFlash = std::pow(1.0f - r, 2.4f);

                float ray1 = std::sin(angle * 19.0f + 0.3f);
                float ray2 = std::sin(angle * 31.0f - 1.4f);
                float ray3 = std::cos(angle * 47.0f + 2.1f);
                float rayMix = (ray1 * 0.4f + ray2 * 0.35f + ray3 * 0.25f);
                float sharpLines = (rayMix > 0.35f) ? std::pow((rayMix - 0.35f) / 0.65f, 1.8f) : 0.0f;
                sharpLines *= (1.0f - r);

                float alphaF = coreFlash * 1.4f + sharpLines * 0.85f;
                int a = static_cast<int>((std::min)(1.0f, (std::max)(0.0f, alphaF)) * 255.0f);

                DrawPixelSoftImage(muzzleSoft, x, y, 255, 255, 255, a);
            }
        }
        muzzleTexHandle_ = CreateGraphFromSoftImage(muzzleSoft);
        DeleteSoftImage(muzzleSoft);
    }

    // ---------------------------------------------------------
    // 5. スパークル用テクスチャ（鋭い光の粒＋十字閃光）
    // ---------------------------------------------------------
    const int SSIZE = 128;
    int sparkSoft = MakeARGB8ColorSoftImage(SSIZE, SSIZE);
    if (sparkSoft != -1)
    {
        float half = (SSIZE - 1) * 0.5f;
        for (int y = 0; y < SSIZE; ++y)
        {
            float ny = (y - half) / half;
            for (int x = 0; x < SSIZE; ++x)
            {
                float nx = (x - half) / half;
                float r = std::hypot(nx, ny);
                if (r >= 1.0f)
                {
                    DrawPixelSoftImage(sparkSoft, x, y, 255, 255, 255, 0);
                    continue;
                }

                float softGlow = std::pow(1.0f - r, 2.6f);
                float hotCenter = (r < 0.32f) ? std::pow(1.0f - (r / 0.32f), 1.8f) : 0.0f;
                float crossX = (std::max)(0.0f, 1.0f - std::abs(ny) * 7.5f) * (1.0f - std::abs(nx));
                float crossY = (std::max)(0.0f, 1.0f - std::abs(nx) * 7.5f) * (1.0f - std::abs(ny));
                float starFlare = std::pow(crossX + crossY, 1.6f) * 0.85f;

                float alphaF = softGlow * 0.85f + hotCenter * 1.2f + starFlare;
                int a = static_cast<int>((std::min)(1.0f, (std::max)(0.0f, alphaF)) * 255.0f);

                DrawPixelSoftImage(sparkSoft, x, y, 255, 255, 255, a);
            }
        }
        sparkleTexHandle_ = CreateGraphFromSoftImage(sparkSoft);
        DeleteSoftImage(sparkSoft);
    }
}

void ZoltraakMagic::Init()
{
    GenericMagic::Init();
    collisionRadius_ = 168.0f;

    if (projectileComp_)
    {
        projectileComp_->SetActive(false);
        projectileComp_->SetOnExpire(nullptr);
    }

    CreateProceduralTextures();
    CreateProceduralSounds();
}

void ZoltraakMagic::Fire(const Transform& spawnTransform, VECTOR dir)
{
    GenericMagic::Fire(spawnTransform, dir);

    if (projectileComp_)
    {
        projectileComp_->SetActive(false);
    }

    originPos_ = spawnTransform.pos;
    fireDir_ = VNorm(dir);
    transform_.pos = originPos_;
    transform_.quaRot = isRemote_ ? Quaternion::LookRotation(fireDir_) : spawnTransform.quaRot;
    hitCooldown_ = 0.0f;
    currentTime_ = 0.0f;

    // 発射インパクト音（単発）＋ 照射ループ音を開始
    StopAllSounds();
    if (fireSeHandle_ != -1)
    {
        PlaySoundMem(fireSeHandle_, DX_PLAYTYPE_BACK);
    }
    if (loopSeHandle_ != -1)
    {
        PlaySoundMem(loopSeHandle_, DX_PLAYTYPE_LOOP);
    }
}

void ZoltraakMagic::Update()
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

        if (hitCooldown_ > 0.0f)
        {
            hitCooldown_ -= dt;
        }

        if (isRemote_)
        {
            transform_.pos = originPos_;
            transform_.quaRot = Quaternion::LookRotation(fireDir_);
        }
        else
        {
            VECTOR cPos = mainCamera.GetPos();
            VECTOR cTarget = mainCamera.GetTargetPos();
            VECTOR cDir = VNorm(VSub(cTarget, cPos));

            // 魔法陣の中心と完全に一致させる
            originPos_ = VAdd(cPos, VScale(cDir, SPAWN_DISTANCE));
            fireDir_ = cDir;
            transform_.pos = originPos_;
            transform_.quaRot = mainCamera.GetQuaRot();

            syncTimer_ += dt;
            if (syncTimer_ >= 0.05f)
            {
                syncTimer_ = 0.0f;
                NetworkManager::GetInstance().SendMagicUpdate(originPos_, fireDir_);
            }

            auto& ins = InputManager::GetInstance();
            if (currentTime_ > 0.3f &&
                (ins.IsTrgMouseLeft() || CheckHitKey(KEY_INPUT_RETURN) || ins.IsTrgDown(KEY_INPUT_TAB)))
            {
                StopAllSounds();
                if (endSeHandle_ != -1)
                {
                    PlaySoundMem(endSeHandle_, DX_PLAYTYPE_BACK);
                }

                NetworkManager::GetInstance().SendMagicEnd();
                Destroy();
            }
        }
    }
    else
    {
        StopAllSounds();
    }
}

void ZoltraakMagic::Draw()
{
    if (!isAlive_)
    {
        GenericMagic::Draw();
        return;
    }

    VECTOR startPos = originPos_;
    VECTOR dir = fireDir_;
    VECTOR camPos = mainCamera.GetPos();

    if (!isRemote_)
    {
        VECTOR cTarget = mainCamera.GetTargetPos();
        dir = VNorm(VSub(cTarget, camPos));
        startPos = VAdd(camPos, VScale(dir, SPAWN_DISTANCE));
    }

    RefreshDxLibDirect3DSetting();

    SetUseLighting(FALSE);
    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(FALSE);
    SetUseBackCulling(DX_CULLING_NONE);
    SetTextureAddressModeUV(DX_TEXADDRESS_WRAP, DX_TEXADDRESS_WRAP);

    VECTOR refUp = (std::abs(dir.y) > 0.95f) ? VGet(1.0f, 0.0f, 0.0f) : VGet(0.0f, 1.0f, 0.0f);
    VECTOR axisX = VNorm(VCross(refUp, dir));
    VECTOR axisY = VNorm(VCross(dir, axisX));

    const int DOME_SEGS = 12;
    const int BODY_SEGS = 36;
    const int TOTAL_SEGS = DOME_SEGS + BODY_SEGS;
    const int RADIAL_SEGS = 32;
    const float TOTAL_LEN = END_DISTANCE;
    const float DOME_BACK_LEN = 240.0f;

    // ---------------------------------------------------------
    // 1. 後ろの半球ドーム〜胴体〜先端閉じまで1本の連続メッシュで描画
    // ---------------------------------------------------------
    auto drawContinuousBeam = [&](int texHandle, float baseRadius, COLOR_U8 rgbCol, int baseAlpha,
        float uStart, float uScale, float vRepeat, float rotOffset, float waveAmp)
        {
            if (texHandle == -1) return;

            VERTEX3D verts[RADIAL_SEGS * 6]{};
            COLOR_U8 spc = GetColorU8(0, 0, 0, 0);

            auto evalRing = [&](int idx, float& outD, float& outProf, float& outFade, float& outWaveMask)
                {
                    if (idx <= DOME_SEGS)
                    {
                        float rate = static_cast<float>(idx) / DOME_SEGS;
                        float theta = rate * 1.5707963f;
                        outD = -DOME_BACK_LEN * std::cos(theta);
                        outProf = std::sin(theta);
                        outFade = (idx == 0) ? 0.0f : (std::min)(1.0f, rate * 2.5f);
                        outWaveMask = 0.0f;
                    }
                    else
                    {
                        float bodyRate = static_cast<float>(idx - DOME_SEGS) / BODY_SEGS;
                        float t = std::pow(bodyRate, 2.3f);
                        outD = TOTAL_LEN * t;

                        float passSwell = 0.06f * std::sin((std::min)(1.0f, t * 25.0f) * 3.14159265f);
                        float taper = 1.0f - 0.42f * std::pow(t, 0.55f);

                        float tipClose = 1.0f;
                        if (t > 0.90f)
                        {
                            float tipRate = (t - 0.90f) / 0.10f;
                            tipClose = std::cos((std::min)(1.0f, tipRate) * 1.5707963f);
                        }

                        outProf = (std::max)(0.0f, (taper + passSwell) * tipClose);
                        outFade = (t > 0.94f) ? (std::max)(0.0f, 1.0f - (t - 0.94f) / 0.06f) : 1.0f;
                        outWaveMask = (std::min)(1.0f, t * 30.0f) * tipClose;
                    }
                };

            for (int i = 0; i < TOTAL_SEGS; ++i)
            {
                float d0, prof0, fade0, wMask0;
                float d1, prof1, fade1, wMask1;
                evalRing(i, d0, prof0, fade0, wMask0);
                evalRing(i + 1, d1, prof1, fade1, wMask1);

                VECTOR c0 = VAdd(startPos, VScale(dir, d0));
                VECTOR c1 = VAdd(startPos, VScale(dir, d1));

                COLOR_U8 col0 = GetColorU8(rgbCol.r, rgbCol.g, rgbCol.b, static_cast<int>(baseAlpha * fade0));
                COLOR_U8 col1 = GetColorU8(rgbCol.r, rgbCol.g, rgbCol.b, static_cast<int>(baseAlpha * fade1));

                float u0 = uStart + ((d0 + DOME_BACK_LEN) * 0.00035f) * uScale;
                float u1 = uStart + ((d1 + DOME_BACK_LEN) * 0.00035f) * uScale;

                float phase0 = d0 * 0.0024f - currentTime_ * 14.0f;
                float phase1 = d1 * 0.0024f - currentTime_ * 14.0f;

                for (int j = 0; j < RADIAL_SEGS; ++j)
                {
                    float a0 = rotOffset + (static_cast<float>(j) / RADIAL_SEGS) * 6.2831853f;
                    float a1 = rotOffset + (static_cast<float>(j + 1) / RADIAL_SEGS) * 6.2831853f;

                    float w00 = 1.0f + (waveAmp * wMask0) * (std::sin(phase0 + a0 * 2.0f) * 0.6f + std::cos(phase0 * 1.7f - a0 * 3.0f) * 0.4f);
                    float w01 = 1.0f + (waveAmp * wMask0) * (std::sin(phase0 + a1 * 2.0f) * 0.6f + std::cos(phase0 * 1.7f - a1 * 3.0f) * 0.4f);
                    float w10 = 1.0f + (waveAmp * wMask1) * (std::sin(phase1 + a0 * 2.0f) * 0.6f + std::cos(phase1 * 1.7f - a0 * 3.0f) * 0.4f);
                    float w11 = 1.0f + (waveAmp * wMask1) * (std::sin(phase1 + a1 * 2.0f) * 0.6f + std::cos(phase1 * 1.7f - a1 * 3.0f) * 0.4f);

                    float r00 = baseRadius * prof0 * w00;
                    float r01 = baseRadius * prof0 * w01;
                    float r10 = baseRadius * prof1 * w10;
                    float r11 = baseRadius * prof1 * w11;

                    VECTOR dir0 = VAdd(VScale(axisX, std::cos(a0)), VScale(axisY, std::sin(a0)));
                    VECTOR dir1 = VAdd(VScale(axisX, std::cos(a1)), VScale(axisY, std::sin(a1)));

                    VECTOR p00 = VAdd(c0, VScale(dir0, r00));
                    VECTOR p01 = VAdd(c0, VScale(dir1, r01));
                    VECTOR p10 = VAdd(c1, VScale(dir0, r10));
                    VECTOR p11 = VAdd(c1, VScale(dir1, r11));

                    float v0 = (static_cast<float>(j) / RADIAL_SEGS) * vRepeat;
                    float v1 = (static_cast<float>(j + 1) / RADIAL_SEGS) * vRepeat;

                    int idx = j * 6;
                    verts[idx + 0] = { p00, dir0, col0, spc, u0, v0 };
                    verts[idx + 1] = { p01, dir1, col0, spc, u0, v1 };
                    verts[idx + 2] = { p10, dir0, col1, spc, u1, v0 };

                    verts[idx + 3] = { p10, dir0, col1, spc, u1, v0 };
                    verts[idx + 4] = { p01, dir1, col0, spc, u0, v1 };
                    verts[idx + 5] = { p11, dir1, col1, spc, u1, v1 };
                }

                DrawPolygon3D(verts, RADIAL_SEGS * 2, texHandle, TRUE);
            }
        };

    float scrollFlame = -currentTime_ * beamSpeed_;
    COLOR_U8 pureWhite = GetColorU8(255, 255, 255, 255);
    COLOR_U8 iceBlue = GetColorU8(195, 238, 255, 255);

    // (A) 一番外側：黒紫の闇オーラ
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);
    drawContinuousBeam(darkFlameTexHandle_, 205.0f, pureWhite, 240, scrollFlame, 1.0f, 3.0f, currentTime_ * 0.7f, 0.045f);

    // (B) 中間：白コアにびっしりまとわりつく高密度白粒子＋稲妻
    SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
    drawContinuousBeam(edgeGlowTexHandle_, 184.0f, iceBlue, 245, scrollFlame * 1.4f, 1.4f, 4.0f, currentTime_ * 1.3f, 0.040f);
    drawContinuousBeam(edgeGlowTexHandle_, 168.0f, pureWhite, 220, scrollFlame * 1.9f, 1.8f, 5.0f, -currentTime_ * 1.7f, 0.030f);

    // (C) 中心：くっきりした純白・淡氷青の破壊光線コア
    drawContinuousBeam(coreTexHandle_, 142.0f, iceBlue, 210, 0.0f, 1.0f, 1.0f, 0.0f, 0.012f);
    drawContinuousBeam(coreTexHandle_, 124.0f, pureWhite, 255, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f);

    // ---------------------------------------------------------
    // 2. ビーム表面でバチバチ弾ける微細粒子スパーク ＋ 疾走ストリーク
    // ---------------------------------------------------------
    if (sparkleTexHandle_ != -1)
    {
        SetTextureAddressModeUV(DX_TEXADDRESS_CLAMP, DX_TEXADDRESS_CLAMP);

        const int PARTICLE_COUNT = 160;

        for (int i = 0; i < PARTICLE_COUNT; ++i)
        {
            float h1 = std::fmod(std::sin(i * 12.9898f) * 43758.5453f, 1.0f);
            if (h1 < 0.0f) h1 += 1.0f;
            float h2 = std::fmod(std::sin(i * 78.233f) * 29413.123f, 1.0f);
            if (h2 < 0.0f) h2 += 1.0f;
            float h3 = std::fmod(std::sin(i * 45.164f) * 19283.456f, 1.0f);
            if (h3 < 0.0f) h3 += 1.0f;

            float twinkle = 0.45f + 0.55f * std::sin(currentTime_ * (14.0f + h1 * 18.0f) + h2 * 6.28f);
            float angle = h1 * 6.2831853f + currentTime_ * (1.2f + h2 * 1.8f);
            VECTOR radial = VAdd(VScale(axisX, std::cos(angle)), VScale(axisY, std::sin(angle)));

            VECTOR pPos{};
            VECTOR axisU{};
            VECTOR axisV{};
            COLOR_U8 col{};

            if (i < 40)
            {
                SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
                int alpha = static_cast<int>(255.0f * twinkle);
                col = (i % 3 == 0)
                    ? GetColorU8(255, 255, 255, alpha)
                    : GetColorU8(195, 235, 255, alpha);

                float life = std::fmod(currentTime_ * (1.3f + h2 * 1.1f) + h1, 1.0f);
                float ringR = 175.0f + h2 * 240.0f + life * 85.0f;
                float zJit = (h3 - 0.5f) * 160.0f + life * 120.0f;
                pPos = VAdd(startPos, VScale(radial, ringR));
                pPos = VAdd(pPos, VScale(dir, zJit));

                float lifeScale = std::sin(life * 3.14159265f);
                float size = (9.0f + std::pow(h3, 2.0f) * 20.0f) * lifeScale;

                VECTOR toP = VNorm(VSub(pPos, camPos));
                VECTOR wUp = (std::abs(toP.y) > 0.95f) ? VGet(1.0f, 0.0f, 0.0f) : VGet(0.0f, 1.0f, 0.0f);
                VECTOR rVec = VNorm(VCross(wUp, toP));
                VECTOR uVec = VNorm(VCross(toP, rVec));

                axisU = VScale(rVec, size);
                axisV = VScale(uVec, size);
            }
            else if (i < 115)
            {
                SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
                float progress = std::fmod(h2 + currentTime_ * (1.6f + h1 * 1.4f), 1.0f);
                float tDist = std::pow(progress, 2.1f);
                float along = -120.0f + tDist * (TOTAL_LEN - 100.0f);
                float taper = (along < 0.0f)
                    ? std::sqrt((std::max)(0.0f, 1.0f - (along / -DOME_BACK_LEN) * (along / -DOME_BACK_LEN)))
                    : (1.0f - 0.42f * std::pow(tDist, 0.55f));
                float rad = (132.0f + h3 * 46.0f) * taper;

                pPos = VAdd(startPos, VScale(dir, along));
                pPos = VAdd(pPos, VScale(radial, rad));

                float fade = std::sin(progress * 3.14159265f);
                int alpha = static_cast<int>(255.0f * fade * twinkle);
                col = (i % 2 == 0)
                    ? GetColorU8(255, 255, 255, alpha)
                    : GetColorU8(190, 235, 255, alpha);

                float size = (5.5f + h3 * 9.5f) * (0.6f + 0.4f * twinkle);

                VECTOR toP = VNorm(VSub(pPos, camPos));
                VECTOR wUp = (std::abs(toP.y) > 0.95f) ? VGet(1.0f, 0.0f, 0.0f) : VGet(0.0f, 1.0f, 0.0f);
                VECTOR rVec = VNorm(VCross(wUp, toP));
                VECTOR uVec = VNorm(VCross(toP, rVec));

                axisU = VScale(rVec, size);
                axisV = VScale(uVec, size);
            }
            else
            {
                float progress = std::fmod(h2 + currentTime_ * (1.8f + h1 * 1.3f), 1.0f);
                float tDist = std::pow(progress, 2.0f);
                float along = 40.0f + tDist * (TOTAL_LEN - 200.0f);
                float taper = 1.0f - 0.42f * std::pow(tDist, 0.55f);
                float rad = (155.0f + h3 * 55.0f) * taper;

                pPos = VAdd(startPos, VScale(dir, along));
                pPos = VAdd(pPos, VScale(radial, rad));

                VECTOR toP = VNorm(VSub(pPos, camPos));
                VECTOR sideVec = VCross(dir, toP);
                if (VSquareSize(sideVec) < 0.0001f) sideVec = axisX;
                sideVec = VNorm(sideVec);

                float streakLen = 170.0f + h3 * 280.0f;
                float streakWidth = 8.0f + h1 * 10.0f;

                axisU = VScale(dir, streakLen);
                axisV = VScale(sideVec, streakWidth);

                float fade = std::sin(progress * 3.14159265f);
                if (i % 4 == 0)
                {
                    SetDrawBlendMode(DX_BLENDMODE_ALPHA, static_cast<int>(190.0f * fade));
                    col = GetColorU8(14, 10, 30, 255);
                }
                else
                {
                    SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(225.0f * fade));
                    col = GetColorU8(215, 242, 255, 255);
                }
            }

            VECTOR p0 = VAdd(VSub(pPos, axisU), axisV);
            VECTOR p1 = VSub(VSub(pPos, axisU), axisV);
            VECTOR p2 = VAdd(VAdd(pPos, axisU), axisV);
            VECTOR p3 = VSub(VAdd(pPos, axisU), axisV);

            VERTEX3D v[6]{};
            COLOR_U8 spc = GetColorU8(0, 0, 0, 0);
            VECTOR norm = VGet(0.0f, 1.0f, 0.0f);

            v[0] = { p0, norm, col, spc, 0.0f, 0.0f };
            v[1] = { p1, norm, col, spc, 0.0f, 1.0f };
            v[2] = { p2, norm, col, spc, 1.0f, 0.0f };
            v[3] = { p2, norm, col, spc, 1.0f, 0.0f };
            v[4] = { p1, norm, col, spc, 0.0f, 1.0f };
            v[5] = { p3, norm, col, spc, 1.0f, 1.0f };

            DrawPolygon3D(v, 2, sparkleTexHandle_, TRUE);
        }
    }

    // ステート復元
    SetTextureAddressModeUV(DX_TEXADDRESS_CLAMP, DX_TEXADDRESS_CLAMP);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 255);
    SetUseBackCulling(DX_CULLING_LEFT);
    SetWriteZBuffer3D(TRUE);
    SetUseLighting(TRUE);

#ifdef _DEBUG
    SetUseZBuffer3D(FALSE);
    SetWriteZBuffer3D(FALSE);

    VECTOR dbgStart = GetOriginPos();
    VECTOR dbgEnd = GetEndPos();

    DrawLine3D(dbgStart, dbgEnd, GetColor(0, 255, 0));
    DrawCapsule3D(
        dbgStart,
        dbgEnd,
        collisionRadius_,
        16,
        GetColor(255, 0, 0),
        GetColor(255, 255, 255),
        FALSE
    );
    DrawSphere3D(
        dbgStart,
        collisionRadius_,
        16,
        GetColor(255, 255, 0),
        GetColor(255, 255, 255),
        FALSE
    );

    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(TRUE);
    SetUseLighting(TRUE);
#endif 
}