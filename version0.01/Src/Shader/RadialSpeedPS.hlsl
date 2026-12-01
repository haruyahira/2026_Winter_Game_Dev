struct PS_INPUT
{
    float4 svPos : SV_POSITION;
    float4 diffuse : COLOR0; // 拡散反射の色
    float2 uv : TEXCOORD0; // UV値
    float2 suv : TEXCOORD1; // サブテクスチャのUV値
};

Texture2D tex : register(t0); // テクスチャ
SamplerState texSampler : register(s0); // サンプラー

// ★ステージの b4 / b5 と衝突しないように b6 を使用
cbuffer cbSpeedParam : register(b6)
{
    float g_SpeedRatio; // 0.0f ～ 1.0f（高速飛行の強度）
    float g_Time; // 経過時間（集中線のアニメーション用）
    float g_BlurPower; // ラジアルブラーの強さ
    float g_LineAlpha; // 集中線の濃さ
};

float Hash(float n)
{
    return frac(sin(n) * 43758.5453123);
}

float Noise1D(float x)
{
    float i = floor(x);
    float f = frac(x);
    float u = f * f * (3.0 - 2.0 * f);
    return lerp(Hash(i), Hash(i + 1.0), u);
}

float4 main(PS_INPUT input) : SV_TARGET0
{
    float2 uv = input.uv;
    float2 center = float2(0.5, 0.5);
    float2 dir = uv - center;
    float dist = length(dir);

    // 1. ラジアルブラー（画面中央はクリアに保ち、周辺だけ流す）
    float blurMask = saturate((dist - 0.16) / 0.42);
    float blurStrength = g_BlurPower * g_SpeedRatio * blurMask;

    float4 col = float4(0, 0, 0, 0);
    const int SAMPLE_COUNT = 8;

    [unroll]
    for (int i = 0; i < SAMPLE_COUNT; ++i)
    {
        float scale = 1.0 - blurStrength * ((float) i / (float) (SAMPLE_COUNT - 1));
        float2 sampleUV = center + dir * scale;
        col += tex.Sample(texSampler, sampleUV);
    }
    col /= (float) SAMPLE_COUNT;

    // 2. 集中線（極座標によるスピードライン）
    float angle = atan2(dir.y, dir.x);
    float rayCoord = angle * 22.9183; // 約144分割

    float lineNoise = Noise1D(rayCoord);
    float flowNoise = Noise1D(rayCoord * 2.1 - g_Time * 30.0);
    float rawLine = lineNoise * flowNoise;

    float lineIntensity = smoothstep(0.45, 0.78, rawLine);
    float lineMask = saturate((dist - 0.22) / 0.32);
    float finalLine = lineIntensity * lineMask * g_SpeedRatio * g_LineAlpha;

    // 魔力飛行らしい青白い風切り色を加算
    float3 lineColor = float3(0.70, 0.92, 1.0);
    col.rgb += lineColor * finalLine;

    return float4(col.rgb, 1.0);
}