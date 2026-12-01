struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float4 Diffuse : COLOR0;
    float4 Specular : COLOR1;
    float2 TexCoords0 : TEXCOORD0;
    float2 TexCoords1 : TEXCOORD1;
};

Texture2D g_OcclusionTex : register(t0);
SamplerState g_Sampler : register(s0);

cbuffer cbGodRay : register(b4)
{
    float2 g_MoonScreenUV; // 月のテクスチャUV座標
    float g_Density; // 光の伸びる長さ
    float g_Weight; // 1サンプルの明るさ
    float g_Decay; // 距離減衰率
    float g_Exposure; // 全体の強さ
    float2 g_MaxUV; // 有効画面領域の最大UV
};

float4 main(PS_INPUT input) : SV_TARGET0
{
    const int NUM_SAMPLES = 64;

    float2 uv = input.TexCoords0;
    float2 deltaUV = (uv - g_MoonScreenUV) * (1.0f / NUM_SAMPLES) * g_Density;

    float2 sampleUV = uv;
    float illuminationDecay = 1.0f;
    float3 accumColor = float3(0.0f, 0.0f, 0.0f);

    // 境界のテクスチャ補間で外側を拾わないよう少し内側に制限
    float2 safeMaxUV = max(g_MaxUV - float2(0.002f, 0.002f), float2(0.0f, 0.0f));

    for (int i = 0; i < NUM_SAMPLES; ++i)
    {
        sampleUV -= deltaUV;
        float2 clampedUV = clamp(sampleUV, float2(0.001f, 0.001f), safeMaxUV);
        float3 sampleCol = g_OcclusionTex.Sample(g_Sampler, clampedUV).rgb;
        accumColor += sampleCol * illuminationDecay * g_Weight;
        illuminationDecay *= g_Decay;
    }

    return float4(accumColor * g_Exposure, 1.0f);
}