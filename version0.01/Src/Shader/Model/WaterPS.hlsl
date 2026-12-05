#define MAX_POINT_LIGHT 64
#define MAX_SPOT_LIGHT  8

struct PointLightData
{
    float3 pos;
    float range;
    float4 color;
};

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

cbuffer LightEnv : register(b5)
{
    PointLightData pointLights[MAX_POINT_LIGHT];
    int pointLightCount;
    float3 pad1;

    SpotLightData spotLights[MAX_SPOT_LIGHT];
    int spotLightCount;
    float3 pad2;
};

cbuffer WaterParams : register(b6)
{
    float4 waterBounds; // x: minX, y: maxX, z: minZ, w: maxZ
    float4 waterState; // x: waterY, y: time(step_), z: camPos.x, w: camPos.z
    float4 waterStyle; // x: camPos.y, y: waveScale, z: baseAlpha, w: edgeFadeDist
};

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float4 Diffuse : COLOR0;
    float4 Specular : COLOR1;
    float2 TexCoords0 : TEXCOORD0;
};

float Hash21(float2 p)
{
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

float ValueNoise(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);

    float a = Hash21(i);
    float b = Hash21(i + float2(1.0, 0.0));
    float c = Hash21(i + float2(0.0, 1.0));
    float d = Hash21(i + float2(1.0, 1.0));

    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

// 4層の異なるスケール・角度の波を重ねて、人工的な網目感を消す
float GetWaveHeight(float2 xz, float time)
{
    // 回転行列で波の向きをずらし、格子状のパターンを防ぐ
    float2x2 rot = float2x2(0.8, -0.6, 0.6, 0.8);

    float2 p1 = xz * 0.0007 + float2(time * 0.16, time * 0.11);
    float2 p2 = mul(xz, rot) * 0.0019 + float2(-time * 0.21, time * 0.17);
    float2 p3 = xz * 0.0048 + float2(time * 0.27, -time * 0.24);
    float2 p4 = mul(xz, rot) * 0.0110 + float2(-time * 0.35, -time * 0.28);

    float w = 0.0;
    w += ValueNoise(p1) * 0.45;
    w += ValueNoise(p2) * 0.28;
    w += ValueNoise(p3) * 0.17;
    w += ValueNoise(p4) * 0.10;
    return w;
}

float4 main(PS_INPUT input) : SV_TARGET
{
    float worldX = lerp(waterBounds.x, waterBounds.y, input.TexCoords0.x);
    float worldZ = lerp(waterBounds.z, waterBounds.w, input.TexCoords0.y);
    float waterY = waterState.x;
    float3 worldPos = float3(worldX, waterY, worldZ);

    float time = waterState.y;
    float3 camPos = float3(waterState.z, waterStyle.x, waterState.w);
    float waveStrength = waterStyle.y;

    float eps = 24.0;
    float hC = GetWaveHeight(worldPos.xz, time);
    float hX = GetWaveHeight(worldPos.xz + float2(eps, 0.0), time);
    float hZ = GetWaveHeight(worldPos.xz + float2(0.0, eps), time);

    float3 normal = normalize(float3(
        (hC - hX) * waveStrength,
        1.0,
        (hC - hZ) * waveStrength
    ));

    float3 viewDir = normalize(camPos - worldPos);
    float ndotv = saturate(dot(normal, viewDir));
    float fresnel = pow(1.0 - ndotv, 3.5);

    // 夜のボス部屋に馴染む、漆黒に近い深い群青色
    float3 deepNightWater = float3(0.006, 0.014, 0.032);
    float3 moonSkyReflect = float3(0.035, 0.075, 0.145);
    float3 finalColor = lerp(deepNightWater, moonSkyReflect, saturate(fresnel * 0.9 + hC * 0.15));

    // 水面下のほのかな青いゆらめき（控えめにして発光感をなくす）
    float subtleGlow = pow(saturate(hC * 1.1), 4.0) * 0.045;
    finalColor += float3(0.05, 0.18, 0.35) * subtleGlow;

    // 1. 満月（pointLights[0]）の反射（波の頂点だけが鋭く銀青色に光る）
    if (pointLightCount > 0)
    {
        float3 moonDir = normalize(pointLights[0].pos - worldPos);
        float3 halfVec = normalize(moonDir + viewDir);
        float softSpec = pow(saturate(dot(normal, halfVec)), 36.0) * 0.08;
        float sharpSpec = pow(saturate(dot(normal, halfVec)), 180.0) * 1.2;
        finalColor += float3(0.75, 0.85, 1.0) * (softSpec + sharpSpec);
    }

    // 2. 赤い炎（pointLights[1]以降）の映り込み（濡れた水面に赤い光が揺れる）
    int count = min(pointLightCount, MAX_POINT_LIGHT);
    for (int i = 1; i < count; ++i)
    {
        float3 toLight = pointLights[i].pos - worldPos;
        float dist = length(toLight);
        float range = pointLights[i].range;

        if (dist < range && range > 0.001)
        {
            float3 lightDir = toLight / dist;
            float atten = saturate(1.0 - (dist / range));
            atten = atten * atten;

            float diff = saturate(dot(normal, lightDir)) * 0.06;
            float3 halfVec = normalize(lightDir + viewDir);
            float spec = pow(saturate(dot(normal, halfVec)), 56.0) * 1.1;

            finalColor += pointLights[i].color.rgb * (diff + spec) * atten;
        }
    }

    // 外周フェードアウト
    float2 distToEdge = min(
        float2(worldX - waterBounds.x, worldZ - waterBounds.z),
        float2(waterBounds.y - worldX, waterBounds.w - worldZ)
    );
    float edgeFactor = saturate(min(distToEdge.x, distToEdge.y) / max(waterStyle.w, 1.0));

    // 水の透明度を下げて、柱の根元や石の側面が水に沈んでいく様子を見せる
    float alpha = saturate(waterStyle.z + fresnel * 0.35) * edgeFactor;
    return float4(finalColor, alpha);
}