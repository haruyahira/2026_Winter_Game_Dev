struct PS_INPUT
{
    float4 pos : SV_POSITION;
    float4 dif : COLOR0;
    float4 spc : COLOR1;
    float2 uv : TEXCOORD0;
    float2 su : TEXCOORD1;
};

cbuffer cbParam : register(b4)
{
    float time;
    float beamSpeed;
    float isMuzzle; // 0.0 = ビーム本体, 1.0 = 砲口の衝撃波＆放射スパーク
    float dummy;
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
    float2 u = f * f * (3.0 - 2.0 * f);

    float a = Hash21(i);
    float b = Hash21(i + float2(1.0, 0.0));
    float c = Hash21(i + float2(0.0, 1.0));
    float d = Hash21(i + float2(1.0, 1.0));

    return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

float Fbm(float2 p)
{
    float v = 0.0;
    float amp = 0.5;
    for (int i = 0; i < 4; ++i)
    {
        v += amp * ValueNoise(p);
        p = p * 2.05 + float2(37.2, 91.7);
        amp *= 0.5;
    }
    return v;
}

float4 main(PS_INPUT input) : SV_TARGET0
{
    // ---------------------------------------------------------
    // パターンA：砲口の衝撃波リング＆放射状の鋭い白黒スパーク（正面から見たときの要）
    // ---------------------------------------------------------
    if (isMuzzle > 0.5f)
    {
        float2 p = (input.uv - 0.5f) * 2.0f; // -1.0 ～ +1.0
        float r = length(p);
        if (r > 1.0f)
            discard;

        float angle = atan2(p.y, p.x);

        // 放射状に走る鋭いスピードライン（極座標ノイズ）
        float rayNoise = ValueNoise(float2(angle * 28.0f, r * 3.0f - time * 18.0f));
        float sharpSpikes = smoothstep(0.58f, 0.88f, rayNoise) * smoothstep(0.10f, 0.45f, r) * (1.0f - r);

        // 歪んだ衝撃波リング（3枚目のようなうねる白と黒の輪）
        float ringDistort = 0.06f * sin(angle * 3.0f + time * 14.0f) + 0.03f * cos(angle * 5.0f - time * 20.0f);
        float ringPos = abs(r - (0.48f + ringDistort));
        float whiteRing = smoothstep(0.14f, 0.01f, ringPos);
        float blackRing = smoothstep(0.22f, 0.04f, ringPos);

        // 中心の超高輝度コア閃光
        float centerCore = smoothstep(0.32f, 0.02f, r);

        // 外周の黒と白の激しい渦
        float swirl = Fbm(float2(angle * 4.0f + r * 3.0f, r * 5.0f - time * 12.0f));
        float blackSwirl = smoothstep(0.38f, 0.65f, swirl) * smoothstep(0.15f, 0.55f, r) * smoothstep(0.95f, 0.50f, r);

        float whiteVal = saturate(centerCore * 1.4f + whiteRing * 1.1f + sharpSpikes * 1.3f);
        float blackVal = saturate(blackRing * 0.85f + blackSwirl * 0.90f);

        float alpha = saturate(max(whiteVal, blackVal) * smoothstep(1.0f, 0.72f, r));
        // 黒い領域から白い閃光が浮き上がるコントラスト
        float3 col = lerp(float3(0.01f, 0.01f, 0.02f), float3(1.0f, 1.0f, 1.0f), saturate(whiteVal / max(0.001f, alpha)));

        return float4(col, alpha);
    }

    // ---------------------------------------------------------
    // パターンB：ビーム本体（ポリゴン角ゼロの白黒プラズマ奔流）
    // input.uv.x : 0.0(砲口) ～ 1.0(奥)
    // input.uv.y : 0.0(上端) ～ 0.5(中心軸) ～ 1.0(下端)
    // ---------------------------------------------------------
    float distFromCenter = abs(input.uv.y - 0.5f) * 2.0f; // 0.0(中心) ～ 1.0(外端)

    // 奥へ高速で流れる2層の乱流ノイズ
    float2 uv1 = float2(input.uv.x * 24.0f - time * beamSpeed * 3.5f, input.uv.y * 5.0f);
    float2 uv2 = float2(input.uv.x * 42.0f - time * beamSpeed * 5.2f, input.uv.y * 9.0f + time * 1.5f);

    float n1 = Fbm(uv1);
    float n2 = Fbm(uv2 + float2(n1 * 2.0f, n1 * 1.2f));
    float turbulence = (n1 * 0.55f + n2 * 0.65f) - 0.5f; // -0.5 ～ +0.5

    // 中心軸をノイズでわずかに蛇行させる（定規のような直線を消す）
    float warpedDist = abs((input.uv.y - 0.5f) * 2.0f + turbulence * 0.22f);

    // 1. 中心の真っ白な高密度コア
    float coreWidth = 0.22f + turbulence * 0.08f;
    float whiteCore = smoothstep(coreWidth + 0.06f, coreWidth - 0.04f, warpedDist);

    // 2. 白コアを縁取る「漆黒の闇オーラ」（うねりながら白を挟み込む）
    float darkOuter = 0.52f + turbulence * 0.32f;
    float blackAura = smoothstep(darkOuter + 0.14f, darkOuter - 0.08f, warpedDist);

    // 3. 一番外側を走る白銀の鋭い稲妻・風切り筋
    float ridge = 1.0f - abs(n2 * 2.0f - 1.0f);
    float outerLightning = pow(saturate(ridge), 4.0f) * smoothstep(0.95f, 0.20f, warpedDist) * 1.4f;

    // 根元(uv.x=0)は丸く収束させ、奥(uv.x=1)まで途切れさせない
    float startCap = smoothstep(0.0f, 0.025f, input.uv.x);

    float whiteTotal = saturate(whiteCore + outerLightning) * startCap;
    float alpha = saturate(max(whiteTotal, blackAura * 0.92f)) * startCap * smoothstep(1.0f, 0.78f, warpedDist);

    if (alpha < 0.01f)
        discard;

    // 黒いオーラの上に純白のコアと稲妻が乗る合成
    float3 finalColor = lerp(float3(0.01f, 0.01f, 0.02f), float3(1.0f, 1.0f, 1.0f), saturate(whiteTotal / max(0.001f, alpha)));

    return float4(finalColor, alpha);
}