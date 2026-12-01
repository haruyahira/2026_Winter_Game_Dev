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

// ポイントライト環境パラメータ（レジスタ b5）
#define MAX_POINT_LIGHT 32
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
    // ボス部屋内部（扉より奥）なら 100% 光が届く
    if (worldPos.z >= g_doorZ)
    {
        return 1.0f;
    }

    // 扉が存在する（閉じている）場合は渡り廊下へ一切漏らさない
    if (g_doorOpen <= 0.001f)
    {
        return 0.0f;
    }

    // ピクセルから月へ向かう光線が「扉の面 (Z = g_doorZ)」を通過する位置を計算
    float denom = lightPos.z - worldPos.z;
    if (denom <= 0.001f)
    {
        return 0.0f;
    }

    float t = (g_doorZ - worldPos.z) / denom;
    float2 hitXY = worldPos.xy + (lightPos.xy - worldPos.xy) * t;

    // 通過点 hitXY が扉の開口部 (g_doorMinXY ～ g_doorMaxXY) の内側にあるか判定
    float2 insideMin = smoothstep(g_doorMinXY - g_edgeSoftness, g_doorMinXY + g_edgeSoftness, hitXY);
    float2 insideMax = 1.0f - smoothstep(g_doorMaxXY - g_edgeSoftness, g_doorMaxXY + g_edgeSoftness, hitXY);

    return insideMin.x * insideMin.y * insideMax.x * insideMax.y * g_doorOpen;
}

// ====================================================
// メイン関数
// ====================================================
float4 main(PS_INPUT PSInput) : SV_TARGET0
{
    // テクスチャーの色を取得
    float4 color = diffuseMapTexture.Sample(diffuseMapSampler, PSInput.uv);
    if (color.a < 0.01f)
    {
        discard;
    }
    
    // ベースライト計算（平行光源）
    float lightDot = max(dot(PSInput.normal, -g_light_dir), 0.0f);
    float3 totalLight = lightDot * g_diff_color.rgb;
    
    float3 pos = PSInput.worldPos;

    // ポイントライトの加算
    for (int i = 0; i < g_pointLightCount; i++)
    {
        float doorMask = 1.0f;

        // 0番（月光主光源）と 1番（照り返し補助光）に扉の遮蔽・隙間漏れ判定を適用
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
            
            // 距離減衰（遠くの床まで柔らかく光が届くように二乗減衰にする）
            float atten = saturate(1.0f - (distance / g_pointLights[i].range));
            float attenuation = atten * atten;
            
            // ハーフランバート（角度が浅い床面にも確実に光を回す）
            float nDotL = dot(PSInput.normal, lightDir) * 0.5f + 0.5f;
            
            totalLight += g_pointLights[i].color.rgb * nDotL * attenuation * doorMask;
        }
    }

    // 環境光を足し合わせる
    float3 finalLight = totalLight + g_ambient_color.rgb;
    float3 rgb = color.rgb * finalLight;

    // 巨大ポリゴン（床）が真っ黒になる原因の頂点フォグを無効化する！
    // rgb *= PSInput.fogFactor;
    
    return float4(rgb, color.a);
}