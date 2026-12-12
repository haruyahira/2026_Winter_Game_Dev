// VS/PS共通
#include "../Common/VertexToPixelHeader.hlsli"

// IN
#define PS_INPUT VertexToPixelLitFog

// PS
#include "../Common/Pixel/PixelShader3DHeader.hlsli"

// 基本パラメータ（レジスタ b4）※元のまま
cbuffer cbParam : register(b4)
{
    float4 g_diff_color;
    float4 g_ambient_color;
    float3 g_light_dir;
    float dummy1;

    float g_time;
    float g_offset;
    float dummy2;
    float dummy3;
}

// 追加：扉ポータルパラメータ（レジスタ b6）
cbuffer cbDoorPortal : register(b6)
{
    float2 g_doorMinXY; // 扉開口部の左下 (X, Y)
    float g_doorZ; // 扉のZ座標（渡り廊下側の面）
    float g_doorOpen; // 0.0=扉あり(遮断), 1.0=扉なし(隙間から光が漏れる)

    float2 g_doorMaxXY; // 扉開口部の右上 (X, Y)
    float g_edgeSoftness; // 光のフチの柔らかさ
    float g_padPortal;
}

// 追加：二段階ホログラム・ハイトディゾルブパラメータ（レジスタ b7）
cbuffer cbBossDissolve : register(b7)
{
    float g_holoThresholdY; // 第1段階：ホログラムが出現する高さ (Y座標)
    float g_solidThresholdY; // 第2段階：本来の色がつく高さ (Y座標)
    float g_dissolveActive; // 1.0=ディゾルブ有効, 0.0=無効
    float g_dissolveTime; // アニメーション時間

    float3 g_edgeColor; // ホログラムの基本発光色（シアン系）
    float g_edgeIntensity; // 発光の強さ
}

// 追加：通路の周期ポイントライトパラメータ（レジスタ b8）
cbuffer cbRoadPeriodicLight : register(b8)
{
    float g_roadStartZ; // 最初の松明のZ座標
    float g_roadEndZ; // 最後の松明のZ座標
    float g_roadStepZ; // 松明同士のZ間隔
    float g_roadRange; // ライトの届く距離

    float g_roadAbsX; // 左右の壁の松明のX座標（絶対値）
    float g_roadPosY; // 松明のY座標
    float g_roadActive; // 1.0=有効, 0.0=無効
    float g_roadPad;

    float4 g_roadLightColor; // 松明の光の色（強度乗算済み）
}

// ポイントライト環境パラメータ（レジスタ b5）
#define MAX_POINT_LIGHT 64
#define MAX_SPOT_LIGHT 8

struct PointLightData
{
    float3 pos;
    float range;
    float4 color;
};

// C++側とサイズを一致させるためのダミー構造体
struct SpotLightData
{
    float3 pos;
    float range;
    float3 direction;
    float innerConeCos;
    float4 color;
    float outerConeCos;
    float3 padding;
};

cbuffer cbLightEnv : register(b5)
{
    PointLightData g_pointLights[MAX_POINT_LIGHT];
    int g_pointLightCount;
    float3 g_pad1;

    // C++側とサイズを一致させるためのダミー枠
    SpotLightData g_spotLights[MAX_SPOT_LIGHT];
    int g_spotLightCount;
    float3 g_pad2;
};

// ====================================================
// 扉の遮蔽・隙間（ライトポータル）通過判定
// ====================================================
float CalcDoorLightMask(float3 worldPos, float3 lightPos)
{
    if (worldPos.z >= g_doorZ)
    {
        return 1.0f;
    }

    if (g_doorOpen <= 0.001f)
    {
        return 0.0f;
    }

    float denom = lightPos.z - worldPos.z;
    if (denom <= 0.001f)
    {
        return 0.0f;
    }

    float t = (g_doorZ - worldPos.z) / denom;
    float2 hitXY = worldPos.xy + (lightPos.xy - worldPos.xy) * t;

    float2 insideMin = smoothstep(g_doorMinXY - g_edgeSoftness, g_doorMinXY + g_edgeSoftness, hitXY);
    float2 insideMax = 1.0f - smoothstep(g_doorMaxXY - g_edgeSoftness, g_doorMaxXY + g_edgeSoftness, hitXY);

    return insideMin.x * insideMin.y * insideMax.x * insideMax.y * g_doorOpen;
}

// ====================================================
// 通路の周期ポイントライト計算（最寄りの左右2灯のみ計算）
// ====================================================
float3 CalcRoadPeriodicLight(float3 worldPos, float3 normal)
{
    if (g_roadActive <= 0.5f || g_roadStepZ <= 0.001f)
    {
        return float3(0.0f, 0.0f, 0.0f);
    }

    // 範囲外なら即リターン（ボス部屋側などへの漏れ防止）
    if (worldPos.z < g_roadStartZ - g_roadRange || worldPos.z > g_roadEndZ + g_roadRange)
    {
        return float3(0.0f, 0.0f, 0.0f);
    }

    // このピクセルに最も近い松明のZ座標を数式で一発特定する
    float idx = round((worldPos.z - g_roadStartZ) / g_roadStepZ);
    float nearestZ = clamp(g_roadStartZ + idx * g_roadStepZ, g_roadStartZ, g_roadEndZ);

    float3 sum = float3(0.0f, 0.0f, 0.0f);

    // 左壁(-g_roadAbsX) と 右壁(+g_roadAbsX) の2灯分だけ既存のポイントライトと同じ式で計算
    [unroll]
    for (int side = -1; side <= 1; side += 2)
    {
        float3 lightPos = float3(g_roadAbsX * side, g_roadPosY, nearestZ);
        float3 lightVec = lightPos - worldPos;
        float distance = length(lightVec);

        if (distance < g_roadRange)
        {
            float3 lightDir = lightVec / max(distance, 0.0001f);
            float atten = saturate(1.0f - (distance / g_roadRange));
            float attenuation = atten * atten;
            float nDotL = dot(normal, lightDir) * 0.5f + 0.5f;

            sum += g_roadLightColor.rgb * nDotL * attenuation;
        }
    }

    return sum;
}

// セルごとの疑似乱数（デジタルブロック用）
float Hash3D(float3 p)
{
    return frac(sin(dot(p, float3(12.9898f, 78.233f, 37.719f))) * 43758.5453f);
}

// ====================================================
// メイン関数
// ====================================================
float4 main(PS_INPUT PSInput) : SV_TARGET0
{
    float3 pos = PSInput.worldPos;

    // ----------------------------------------------------
    // 二段階ホログラム ＋ カラー化ディゾルブ判定
    // ----------------------------------------------------
    bool isHologramStage = false;
    float3 holoColor = float3(0.0f, 0.0f, 0.0f);
    float colorizeFlash = 0.0f;

    if (g_dissolveActive > 0.5f)
    {
        float waveHolo = (sin(pos.x * 0.006f + g_dissolveTime * 3.0f) + cos(pos.z * 0.006f)) * 35.0f;
        float diffHolo = (g_holoThresholdY + waveHolo) - pos.y;

        // 1. 第1段階（ホログラム出現高さ）より上はまだ何も描画しない
        clip(diffHolo);

        float waveSolid = (sin(pos.x * 0.005f - g_dissolveTime * 2.0f) + cos(pos.z * 0.005f)) * 35.0f;
        float diffSolid = (g_solidThresholdY + waveSolid) - pos.y;

        // 2. ホログラム高さより下 かつ 実体化高さより上 ＝「第1段階：ホログラム状態」
        if (diffSolid < 0.0f)
        {
            isHologramStage = true;

            // ワールド空間の四角いグリッド模様
            float gridSize = 90.0f;
            float3 cellId = floor(pos / gridSize);
            float3 cellUv = frac(pos / gridSize);
            float rnd = Hash3D(cellId);

            // ホログラムの最先端（上端 350.0f の区間）だけはブロックがバラバラと組み上がる演出にする
            float tipWidth = 350.0f;
            if (diffHolo < tipWidth)
            {
                float tipProgress = saturate(diffHolo / tipWidth);
                float3 boxEdge = step(0.06f, cellUv) * step(cellUv, 0.94f);
                float inBlock = boxEdge.x * boxEdge.y * boxEdge.z;

                if (inBlock < 0.5f || step(1.0f - tipProgress, rnd) < 0.5f)
                {
                    clip(-1.0f);
                }
            }

            // 組み上がった後のホログラム本体（半透明の電脳グリッド＋輪郭発光＋走査線）
            float3 lineMask = 1.0f - (step(0.05f, cellUv) * step(cellUv, 0.95f));
            float gridLine = saturate(max(lineMask.x, max(lineMask.y, lineMask.z)));

            // モデルの角や彫り（法線の変化）を強調してシルエットをくっきり見せる
            float modelEdge = saturate(length(fwidth(PSInput.normal)) * 3.0f);

            // 流れる走査線
            float scanline = 0.78f + 0.22f * sin(pos.y * 0.16f - g_dissolveTime * 12.0f);

            // ベースのホログラム発光 + グリッド線 + エッジ強調
            float holoPattern = 0.35f + gridLine * 0.45f + modelEdge * 0.75f;
            holoColor = g_edgeColor * (g_edgeIntensity * holoPattern * scanline);

            // ホログラム出現の最先端ラインを白く光らせる
            if (diffHolo < 160.0f)
            {
                float tipGlow = 1.0f - (diffHolo / 160.0f);
                holoColor += float3(0.9f, 1.2f, 1.4f) * (tipGlow * tipGlow * g_edgeIntensity);
            }
        }
        else
        {
            // 3. 第2段階：本来の色がついた直後の「カラー定着フラッシュ帯」
            float flashWidth = 220.0f;
            if (diffSolid < flashWidth)
            {
                float t = 1.0f - (diffSolid / flashWidth);
                colorizeFlash = t * t;
            }
        }
    }

    // テクスチャーの色を取得
    float4 color = diffuseMapTexture.Sample(diffuseMapSampler, PSInput.uv);
    if (color.a < 0.01f)
    {
        discard;
    }

    // 第1段階（ホログラム区間）ならテクスチャ色を上書きしてホログラム表示で出力
    if (isHologramStage)
    {
        return float4(holoColor, 1.0f);
    }
    
    // ----------------------------------------------------
    // 第2段階：本来のテクスチャ＋ライティング描画
    // ----------------------------------------------------
    float lightDot = max(dot(PSInput.normal, -g_light_dir), 0.0f);
    float3 totalLight = lightDot * g_diff_color.rgb;

    // 通路の周期ポイントライトを加算（32灯ループの代わりに最寄り左右2灯のみ計算）
    totalLight += CalcRoadPeriodicLight(pos, PSInput.normal);

    for (int i = 0; i < g_pointLightCount; i++)
    {
        float doorMask = 1.0f;

        if (i <= 1)
        {
            doorMask = CalcDoorLightMask(pos, g_pointLights[i].pos);
            if (doorMask <= 0.001f)
            {
                continue;
            }
        }

        float3 lightVec = g_pointLights[i].pos - pos;
        float distance = length(lightVec);
        
        if (distance < g_pointLights[i].range)
        {
            float3 lightDir = normalize(lightVec);
            float atten = saturate(1.0f - (distance / g_pointLights[i].range));
            float attenuation = atten * atten;
            float nDotL = dot(PSInput.normal, lightDir) * 0.5f + 0.5f;
            
            totalLight += g_pointLights[i].color.rgb * nDotL * attenuation * doorMask;
        }
    }

    float3 finalLight = totalLight + g_ambient_color.rgb;
    float3 rgb = color.rgb * finalLight;

    // ホログラムから本来の色へ切り替わる境界線を明るく発光させる
    if (colorizeFlash > 0.0f)
    {
        float3 flashTint = lerp(g_edgeColor, float3(1.0f, 0.95f, 0.85f), 0.6f);
        rgb += flashTint * (colorizeFlash * g_edgeIntensity * 1.5f);
    }
    
    return float4(rgb, color.a);
}